// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/old_name_takeover.h"

#include "friend/stored_seat.h"
#include "game/running_game.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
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
const auto kSettings = QStringLiteral("settings"); // as something that has arrived
constexpr int kMostAttempts = 3;
constexpr int kLongestWait = 10'000; // milliseconds without a window

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
constexpr auto kPathCase = Qt::CaseInsensitive;
#else
constexpr auto kPathCase = Qt::CaseSensitive;
#endif

// macOS stores settings of its own in the same place, for example the last folder of a file dialog. A dot in a name
// arrives as a slash.
QStringList ownKeys(const QSettings &settings)
{
    QStringList keys = settings.allKeys();
    keys.removeIf([](const QString &key) {
        return key.startsWith(QStringLiteral("NS")) || key.startsWith(QStringLiteral("Apple"))
            || key.startsWith(QStringLiteral("com/apple/"));
    });
    return keys;
}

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

QJsonObject readObject(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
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
    return ownKeys(*settings).isEmpty() && !QFileInfo::exists(data + kPieces) && !QFileInfo::exists(localData + kSeat)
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
    if (!isDue())
        return;
    if (!QDir().mkpath(new_.localData)) {
        qWarning("Cannot create the folder for the data of the app.");
        return;
    }
    QLockFile lock(new_.localData + QStringLiteral("/takeover.lock"));
    lock.setStaleLockTime(0); // Only counts as left over if the process is gone.
    // Another window may have been faster. If it takes too long, this one starts without the old data. The marker of the
    // other one ensures that settings written meanwhile do not end the takeover.
    if (!lock.tryLock(kLongestWait) || !isDue())
        return;

    readArrived();
    const int attempts = readAttempts() + 1;
    beforeStep_();
    if (!writeMarker(attempts)) {
        qWarning("Cannot write to the folder for the data of the app.");
        return;
    }
    // Each of them, even if another one fails
    const bool filesArrived = takeFiles();
    const bool settingsArrived = takeSettings();
    const bool seatArrived = takeSeat();
    beforeStep_();
    if (filesArrived && settingsArrived && seatArrived)
        QFile::remove(marker());
    else
        writeMarker(attempts);
#endif
}

bool OldNameTakeover::isDue() const
{
    return QFileInfo::exists(marker()) ? readAttempts() < kMostAttempts : new_.isEmpty() && !old_.isEmpty();
}

QString OldNameTakeover::marker() const
{
    return new_.localData + QStringLiteral("/takeover-unfinished");
}

int OldNameTakeover::readAttempts() const
{
    return readObject(marker())[u"attempts"].toInt();
}

void OldNameTakeover::readArrived()
{
    const QJsonArray arrived = readObject(marker())[u"arrived"].toArray();
    for (const QJsonValue &item : arrived)
        arrived_.insert(item.toString());
}

bool OldNameTakeover::writeMarker(int attempts) const
{
    const QJsonObject content{
        {QStringLiteral("attempts"), attempts},
        {QStringLiteral("arrived"), QJsonArray::fromStringList(arrived_.values())},
    };
    QSaveFile file(marker());
    return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(content).toJson()) > 0 && file.commit();
}

bool OldNameTakeover::takeFiles()
{
    bool complete = copy(old_.data + kPieces, new_.data + kPieces);
    complete = copyFiles(old_.localData + kGames, new_.localData + kGames) && complete;
    // Not what is still being downloaded or removed
    const QStringList versions = QDir(old_.localData + kEngines).entryList({QStringLiteral("[0-9]*")}, QDir::Dirs);
    for (const QString &version : versions)
        complete = copy(old_.localData + kEngines + u'/' + version, new_.localData + kEngines + u'/' + version) && complete;
    // Nobody misses these. The old app may be changing them right now.
    copy(old_.cache + kAnalysisCache, new_.cache + kAnalysisCache);
    copyFiles(old_.cache + kResponseCache, new_.cache + kResponseCache);
    return complete;
}

bool OldNameTakeover::takeSettings()
{
    if (arrived_.contains(kSettings))
        return true;
    // The cache comes first, because it can be inside another one.
    for (const auto &folder : {&Places::cache, &Places::localData, &Places::data}) {
        folders_.emplace_back(old_.*folder, new_.*folder);
        // Recent games have addresses without links.
        const QString from = QFileInfo(old_.*folder).canonicalFilePath();
        const QString to = QFileInfo(new_.*folder).canonicalFilePath();
        if (!from.isEmpty())
            folders_.emplace_back(from, to.isEmpty() ? new_.*folder : to);
    }
    const QStringList keys = ownKeys(*old_.settings);
    for (const QString &key : keys) {
        if (new_.settings->contains(key))
            continue;
        beforeStep_();
        new_.settings->setValue(key, moved(old_.settings->value(key)));
    }
    beforeStep_();
    new_.settings->sync();
    if (new_.settings->status() != QSettings::NoError) {
        qWarning("Cannot store the settings of the app under its new name.");
        return false;
    }
    arrived_.insert(kSettings);
    return true;
}

// The game that a crash has interrupted
bool OldNameTakeover::takeSeat()
{
    const QString file = old_.localData + kSeat;
    if (!QFileInfo::exists(file) || arrived_.contains(file))
        return true;
    // Windows of the old app see that somebody has the seat. If one of them has it, it stays there.
    RunningGame owner(old_.localData + QStringLiteral("/running-games"));
    if (!owner.setRunning(true))
        return false;
    if (owner.existsElsewhere())
        return true;
    const SeatStore from(old_.localData);
    const SeatStore to(new_.localData);
    const std::optional<StoredSeat> seat = from.load();
    if (!seat)
        return true;
    beforeStep_();
    if (!to.load())
        to.save(*seat);
    beforeStep_();
    const std::optional<StoredSeat> stored = to.load();
    if (!stored) {
        qWarning("Cannot take over the seat in the interrupted game.");
        return false;
    }
    arrived_.insert(file);
    if (stored->access.token == seat->access.token)
        from.remove();
    return true;
}

bool OldNameTakeover::copy(const QString &from, const QString &to)
{
    const QFileInfo source(from);
    if (!source.exists() || arrived_.contains(from))
        return true;
    if (!QFileInfo::exists(to)) {
        beforeStep_();
        const QString part = to + QStringLiteral(".part");
        remove(part); // left behind by an abort
        const bool copied =
            QDir().mkpath(QFileInfo(to).path()) && (source.isDir() ? copyFolder(from, part) : QFile::copy(from, part));
        beforeStep_();
        if (!copied || !QDir().rename(part, to)) {
            qWarning("Cannot take over %s", qPrintable(from));
            remove(part);
            return false;
        }
    }
    arrived_.insert(from);
    return true;
}

bool OldNameTakeover::copyFiles(const QString &fromFolder, const QString &toFolder)
{
    bool complete = true;
    QDirIterator files(fromFolder, QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString file = files.next();
        complete = copy(file, toFolder + file.mid(fromFolder.size())) && complete;
    }
    return complete;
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
