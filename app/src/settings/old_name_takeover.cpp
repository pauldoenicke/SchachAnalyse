// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/old_name_takeover.h"

#include "friend/stored_seat.h"
#include "game/running_game.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLockFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

namespace {

const auto kOldName = QStringLiteral("SchachAnalyse"); // of the app and of the organization
const auto kPieces = QStringLiteral("/pieces.ini");
const auto kSeat = QStringLiteral("/friend-game.json");
const auto kGames = QStringLiteral("/friend-games");
const auto kEngines = QStringLiteral("/stockfish");
const auto kAnalysisCache = QStringLiteral("/analysis.cache");
const auto kResponseCache = QStringLiteral("/chess.com");
// Exists from the first step to the last one.
const auto kUnfinished = QStringLiteral("/takeover-unfinished");
constexpr int kLongestWait = 60'000; // milliseconds

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
constexpr auto kPathCase = Qt::CaseInsensitive;
#else
constexpr auto kPathCase = Qt::CaseSensitive;
#endif

bool hasFiles(const QString &folder)
{
    return QDirIterator(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories).hasNext();
}

// Stockfish has no folders inside its own.
bool copyFolder(const QString &from, const QString &to)
{
    const QFileInfoList files = QDir(from).entryInfoList(QDir::Files | QDir::Hidden);
    return QDir().mkpath(to) && std::ranges::all_of(files, [&to](const QFileInfo &file) {
        return QFile::copy(file.filePath(), to + u'/' + file.fileName());
    });
}

void remove(const QString &path)
{
    if (QFileInfo(path).isDir())
        QDir(path).removeRecursively();
    else
        QFile::remove(path);
}

} // namespace

OldNameTakeover::Places::Places()
    : settings(std::make_unique<QSettings>()), data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)),
      localData(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)),
      cache(QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
{
    // Otherwise macOS adds the settings that all apps share.
    settings->setFallbacksEnabled(false);
}

bool OldNameTakeover::Places::isEmpty() const
{
    settings->sync(); // Another window may have written some.
    return settings->allKeys().isEmpty() && !QFileInfo::exists(data + kPieces) && !QFileInfo::exists(localData + kSeat)
        && !hasFiles(localData + kGames) && !hasFiles(localData + kEngines);
}

OldNameTakeover::Places OldNameTakeover::oldPlaces()
{
    // Every system derives the places in its own way from these two.
    const QString app = QCoreApplication::applicationName();
    const QString organization = QCoreApplication::organizationName();
    QCoreApplication::setApplicationName(kOldName);
    QCoreApplication::setOrganizationName(kOldName);
    Places places;
    QCoreApplication::setApplicationName(app);
    QCoreApplication::setOrganizationName(organization);
    return places;
}

OldNameTakeover::OldNameTakeover(std::function<void()> beforeStep)
    : beforeStep_(beforeStep ? std::move(beforeStep) : [] { }), old_(oldPlaces())
{
}

OldNameTakeover::~OldNameTakeover() = default;

void OldNameTakeover::run()
{
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS) && !defined(Q_OS_WASM)
    const QString unfinished = new_.localData + kUnfinished;
    const auto isDue = [&] { return QFileInfo::exists(unfinished) || (new_.isEmpty() && !old_.isEmpty()); };
    if (!isDue())
        return;
    if (!QDir().mkpath(new_.localData)) {
        qWarning("Cannot create the folder for the data of the app.");
        return;
    }
    QLockFile lock(new_.localData + QStringLiteral("/takeover.lock"));
    lock.setStaleLockTime(0); // Only counts as left over if the process is gone.
    // Another window may have been faster.
    if (!lock.tryLock(kLongestWait) || !isDue())
        return;

    beforeStep_();
    if (!QFile(unfinished).open(QIODevice::WriteOnly)) {
        qWarning("Cannot write to the folder for the data of the app.");
        return;
    }
    takeFiles();
    takeSettings();
    takeSeat();
    beforeStep_();
    QFile::remove(unfinished);
#endif
}

void OldNameTakeover::takeFiles() const
{
    copy(old_.data + kPieces, new_.data + kPieces);
    copyFiles(old_.localData + kGames, new_.localData + kGames);
    // Not what is still being downloaded or removed
    const QStringList versions = QDir(old_.localData + kEngines).entryList({QStringLiteral("[0-9]*")}, QDir::Dirs);
    for (const QString &version : versions)
        copy(old_.localData + kEngines + u'/' + version, new_.localData + kEngines + u'/' + version);
    copy(old_.cache + kAnalysisCache, new_.cache + kAnalysisCache);
    copyFiles(old_.cache + kResponseCache, new_.cache + kResponseCache);
}

void OldNameTakeover::takeSettings()
{
    // The cache comes first, because it can be inside another one.
    for (const auto &folder : {&Places::cache, &Places::localData, &Places::data}) {
        folders_.emplace_back(old_.*folder, new_.*folder);
        // Recent games have addresses without links.
        const QString from = QFileInfo(old_.*folder).canonicalFilePath();
        const QString to = QFileInfo(new_.*folder).canonicalFilePath();
        if (!from.isEmpty())
            folders_.emplace_back(from, to.isEmpty() ? new_.*folder : to);
    }
    const QStringList keys = old_.settings->allKeys();
    for (const QString &key : keys) {
        if (new_.settings->contains(key))
            continue;
        beforeStep_();
        new_.settings->setValue(key, moved(old_.settings->value(key)));
    }
    beforeStep_();
    new_.settings->sync();
    if (new_.settings->status() != QSettings::NoError)
        qWarning("Cannot store the settings of the app under its new name.");
}

// The game that a crash has interrupted
void OldNameTakeover::takeSeat() const
{
    if (!QFileInfo::exists(old_.localData + kSeat))
        return;
    // Windows of the old app see that somebody has the seat. If one of them has it, it stays there.
    RunningGame owner(old_.localData + QStringLiteral("/running-games"));
    if (!owner.setRunning(true) || owner.existsElsewhere())
        return;
    const SeatStore from(old_.localData);
    const SeatStore to(new_.localData);
    const std::optional<StoredSeat> seat = from.load();
    if (!seat)
        return;
    beforeStep_();
    if (!to.load())
        to.save(*seat);
    beforeStep_();
    if (const std::optional<StoredSeat> stored = to.load(); stored && stored->access.token == seat->access.token)
        from.remove();
}

void OldNameTakeover::copy(const QString &from, const QString &to) const
{
    const QFileInfo source(from);
    if (!source.exists() || QFileInfo::exists(to))
        return;
    beforeStep_();
    const QString part = to + QStringLiteral(".part");
    remove(part); // left behind by an abort
    const bool copied = QDir().mkpath(QFileInfo(to).path()) && (source.isDir() ? copyFolder(from, part) : QFile::copy(from, part));
    beforeStep_();
    if (copied && QDir().rename(part, to))
        return;
    qWarning("Cannot take over %s", qPrintable(from));
    remove(part);
}

void OldNameTakeover::copyFiles(const QString &fromFolder, const QString &toFolder) const
{
    QDirIterator files(fromFolder, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString file = files.next();
        copy(file, toFolder + file.mid(fromFolder.size()));
    }
}

QVariant OldNameTakeover::moved(const QVariant &value) const
{
    switch (value.typeId()) {
    case QMetaType::QUrl: {
        const QUrl url = value.toUrl();
        return url.isLocalFile() ? QUrl::fromLocalFile(movedPath(url.toLocalFile())) : url;
    }
    case QMetaType::QString:
        return movedPath(value.toString());
    case QMetaType::QStringList: {
        QStringList texts = value.toStringList();
        for (QString &text : texts)
            text = movedPath(text);
        return texts;
    }
    default:
        return value;
    }
}

QString OldNameTakeover::movedPath(const QString &path) const
{
    const QString plain = QDir::fromNativeSeparators(path);
    for (const auto &[from, to] : folders_) {
        if (!(plain + u'/').startsWith(from + u'/', kPathCase))
            continue;
        const QString target = to + plain.mid(from.size());
        // Something else that the user keeps there has not been copied.
        if (QFileInfo::exists(path) && !QFileInfo::exists(target))
            return path;
        return plain == path ? target : QDir::toNativeSeparators(target);
    }
    return path;
}
