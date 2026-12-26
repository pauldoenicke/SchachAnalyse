// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/session_store.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "core/notation/uci.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <utility>

namespace {

constexpr int kVersion = 1;
// Several times more than the longest game with all of its variations
constexpr qsizetype kLargest = 16 * 1024 * 1024;
constexpr qsizetype kMostGames = 100;
// One failure can have many reasons, for example an empty battery.
constexpr int kMostFailedStarts = 2;
// Of the files that were put aside and contain nothing unsaved
constexpr int kMostAside = 5;

QByteArray checksumOf(QByteArrayView content)
{
    return QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex();
}

// Reading a PGN numbers the positions anew, so a position is stored as the way to it.
QJsonArray wayTo(const core::Game &game, core::Game::NodeId id)
{
    QStringList moves;
    for (; id != core::Game::kStart; id = game.node(id).parent)
        moves.prepend(QString::fromStdString(core::writeUci(*game.node(id).move)));
    return QJsonArray::fromStringList(moves);
}

// The start of the game if there is no such position. The moves matter more than the place in them.
core::Game::NodeId follow(const core::Game &game, const QJsonArray &way)
{
    core::Game::NodeId id = core::Game::kStart;
    for (const auto &move : way) {
        const auto &children = game.node(id).children;
        const auto next = std::ranges::find_if(children, [&](core::Game::NodeId child) {
            return core::writeUci(*game.node(child).move) == move.toString().toStdString();
        });
        if (next == children.cend())
            return core::Game::kStart;
        id = *next;
    }
    return id;
}

QJsonObject toJson(const KeptGame &kept)
{
    return {
        {QStringLiteral("pgn"), QString::fromStdString(core::writePgn(kept.game))},
        {QStringLiteral("position"), wayTo(kept.game, kept.current)},
        {QStringLiteral("lastPlayed"), wayTo(kept.game, kept.lastPlayed)},
        {QStringLiteral("unsaved"), kept.isModified},
        {QStringLiteral("friend"), kept.isFriendGame},
        {QStringLiteral("received"), kept.isReceived},
        {QStringLiteral("address"), kept.file.url.toString(QUrl::FullyEncoded)},
        {QStringLiteral("fingerprint"), QString::fromLatin1(kept.file.fingerprint.toHex())},
        {QStringLiteral("obstacle"), kept.file.obstacle},
        {QStringLiteral("fileName"), kept.file.name},
    };
}

std::optional<KeptGame> fromJson(const QJsonObject &object)
{
    core::PgnContent pgn = core::readPgn(object[u"pgn"].toString().toStdString());
    if (pgn.games.size() != 1 || !pgn.issues.empty())
        return std::nullopt;
    KeptGame kept;
    kept.game = std::move(pgn.games.front());
    kept.current = follow(kept.game, object[u"position"].toArray());
    kept.lastPlayed = follow(kept.game, object[u"lastPlayed"].toArray());
    kept.isModified = object[u"unsaved"].toBool();
    kept.isFriendGame = object[u"friend"].toBool();
    kept.isReceived = object[u"received"].toBool();
    kept.file = {.url = QUrl(object[u"address"].toString()),
                 .fingerprint = QByteArray::fromHex(object[u"fingerprint"].toString().toLatin1()),
                 .obstacle = object[u"obstacle"].toString(),
                 .name = object[u"fileName"].toString()};
    return kept;
}

// Without the checksum
QByteArray contentOf(const QByteArray &checked)
{
    return checked.sliced(checked.indexOf('\n') + 1);
}

bool isIntact(const QByteArray &checked)
{
    const qsizetype end = checked.indexOf('\n');
    return checked.size() <= kLargest && end >= 0 && checksumOf(contentOf(checked)) == QByteArrayView(checked).first(end);
}

// Nothing if the file cannot be read now, which says nothing about what is in it
std::optional<QByteArray> read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    QByteArray content = file.read(kLargest + 1);
    return file.error() == QFile::NoError ? std::optional(std::move(content)) : std::nullopt;
}

// Only if there is no doubt
bool hasNothingUnsaved(const QByteArray &checked)
{
    const QJsonObject object = QJsonDocument::fromJson(isIntact(checked) ? contentOf(checked) : QByteArray()).object();
    const QJsonArray games = object[u"games"].toArray();
    return object[u"version"].toInt() == kVersion && object[u"games"].isArray()
        && std::ranges::all_of(games, [](const auto &game) { return game[u"unsaved"].isBool() && !game[u"unsaved"].toBool(); });
}

bool replace(const QString &path, const QByteArray &content)
{
    QSaveFile file(path);
    // The rights come first, so that nobody else can open the file before it has any content.
    return file.open(QIODevice::WriteOnly) && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(content) == content.size() && file.commit();
}

} // namespace

QString SessionStore::file() const
{
    return folder_ + QStringLiteral("/last-session.json");
}

QString SessionStore::startsFile() const
{
    return folder_ + QStringLiteral("/last-session.starts");
}

QByteArray SessionStore::write(const StoredSession &session)
{
    QJsonArray games;
    for (const KeptGame &kept : session.games)
        games.append(toJson(kept));
    const QByteArray content = QJsonDocument(QJsonObject{
        {QStringLiteral("version"), kVersion},
        {QStringLiteral("view"), session.view},
        {QStringLiteral("flipped"), session.flipped},
        {QStringLiteral("games"), games},
    }).toJson(QJsonDocument::Compact);
    const QByteArray checked = checksumOf(content) + '\n' + content;
    return checked.size() > kLargest || games.size() > kMostGames ? QByteArray() : checked;
}

RestoredSession SessionStore::load() const
{
    if (!QFile::exists(file()))
        return {};
    const QByteArray checked = read(file()).value_or(QByteArray());
    const QJsonObject object = QJsonDocument::fromJson(isIntact(checked) ? contentOf(checked) : QByteArray()).object();
    if (object[u"version"].toInt() != kVersion || !object[u"games"].isArray())
        return {.session = {}, .isWhole = false};

    const QJsonArray games = object[u"games"].toArray();
    RestoredSession restored{.session = {.games = {}, .view = object[u"view"].toString(), .flipped = object[u"flipped"].toBool()},
                             .isWhole = games.size() <= kMostGames};
    for (qsizetype i = 0; i < std::min(games.size(), kMostGames); ++i) {
        if (std::optional<KeptGame> kept = fromJson(games[i].toObject()))
            restored.session.games.push_back(std::move(*kept));
        else
            restored.isWhole = false;
    }
    if (restored.session.games.empty() && !restored.isWhole)
        return {.session = {}, .isWhole = false}; // The view belongs to the games.
    return restored;
}

bool SessionStore::save(const QByteArray &content) const
{
    return !content.isEmpty() && QDir().mkpath(folder_) && replace(file(), content);
}

bool SessionStore::beginStart() const
{
    if (!QFile::exists(file()))
        return true;
    QFile starts(startsFile());
    const int failed = starts.open(QIODevice::ReadOnly) ? std::max(0, starts.read(8).trimmed().toInt()) : 0;
    starts.close();
    if (failed >= kMostFailedStarts)
        return false;
    // Without this number nobody notices the next failure, for example if the disk is full. Losing the games would be
    // worse than that.
    replace(startsFile(), QByteArray::number(failed + 1));
    return true;
}

void SessionStore::confirmStart() const
{
    QFile::remove(startsFile());
}

QStringList SessionStore::filesAside() const
{
    QStringList names = QDir(folder_).entryList({QStringLiteral("last-session.aside-*.json")}, QDir::Files);
    std::ranges::sort(names, {}, [](const QString &name) { return std::pair(name.size(), name); });
    return names;
}

QString SessionStore::putAside() const
{
    const QStringList before = filesAside();
    const QDir folder(folder_);
    QString name;
    for (int number = 1; name.isEmpty(); ++number) {
        // The newest one always has the highest number.
        const QString next = QStringLiteral("last-session.aside-%1.json").arg(number);
        if (before.isEmpty() || std::pair(next.size(), next) > std::pair(before.constLast().size(), before.constLast()))
            name = next;
    }
    // Renaming never replaces another file, and needs no space.
    if (!QFile::rename(file(), folder.filePath(name)))
        return {};
    confirmStart();

    const std::optional<QByteArray> content = read(folder.filePath(name));
    QStringList saved;
    for (const QString &other : before) {
        const std::optional<QByteArray> old = read(folder.filePath(other));
        if (!old)
            continue;
        if (old == content && old->size() <= kLargest)
            QFile::remove(folder.filePath(other)); // The new one is the same.
        else if (hasNothingUnsaved(*old))
            saved << other;
    }
    for (qsizetype i = 0; i < saved.size() - kMostAside; ++i)
        QFile::remove(folder.filePath(saved[i]));
    return name;
}

std::optional<QStringList> SessionStore::gamesAside(const QString &name) const
{
    // Also from a damaged file or one of a newer version. Whoever loads the text sees what is in it.
    const std::optional<QByteArray> checked = filesAside().contains(name) ? read(QDir(folder_).filePath(name)) : QByteArray();
    if (!checked)
        return std::nullopt;
    const QJsonArray games = QJsonDocument::fromJson(contentOf(*checked)).object()[u"games"].toArray();
    QStringList found;
    for (const auto &game : games) {
        if (const QString pgn = game[u"pgn"].toString().trimmed(); !pgn.isEmpty())
            found << pgn;
    }
    return found;
}

bool SessionStore::deleteAside(const QString &name) const
{
    return !filesAside().contains(name) || QFile::remove(QDir(folder_).filePath(name));
}
