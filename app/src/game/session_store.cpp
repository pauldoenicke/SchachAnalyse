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

namespace {

constexpr int kVersion = 1;
// Several times more than the longest game with all of its variations
constexpr qsizetype kLargest = 16 * 1024 * 1024;
constexpr qsizetype kMostGames = 100;
// One failure can have many reasons, for example an empty battery.
constexpr int kMostFailedStarts = 2;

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

std::optional<core::Game::NodeId> follow(const core::Game &game, const QJsonArray &way)
{
    core::Game::NodeId id = core::Game::kStart;
    for (const auto &move : way) {
        const auto &children = game.node(id).children;
        const auto next = std::ranges::find_if(children, [&](core::Game::NodeId child) {
            return core::writeUci(*game.node(child).move) == move.toString().toStdString();
        });
        if (next == children.cend())
            return std::nullopt;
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
    if (pgn.games.size() != 1)
        return std::nullopt;
    KeptGame kept;
    kept.game = std::move(pgn.games.front());
    const auto current = follow(kept.game, object[u"position"].toArray());
    const auto lastPlayed = follow(kept.game, object[u"lastPlayed"].toArray());
    if (!current || !lastPlayed)
        return std::nullopt;
    kept.current = *current;
    kept.lastPlayed = *lastPlayed;
    kept.isModified = object[u"unsaved"].toBool();
    kept.isFriendGame = object[u"friend"].toBool();
    kept.isReceived = object[u"received"].toBool();
    kept.file = {.url = QUrl(object[u"address"].toString()),
                 .fingerprint = QByteArray::fromHex(object[u"fingerprint"].toString().toLatin1()),
                 .obstacle = object[u"obstacle"].toString(),
                 .name = object[u"fileName"].toString()};
    return kept;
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

std::optional<StoredSession> SessionStore::load() const
{
    QFile file(this->file());
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QByteArray checked = file.read(kLargest + 1);
    const qsizetype end = checked.indexOf('\n');
    if (checked.size() > kLargest || end < 0)
        return std::nullopt;
    const QByteArray content = checked.sliced(end + 1);
    if (checksumOf(content) != QByteArrayView(checked).first(end))
        return std::nullopt;
    const QJsonObject object = QJsonDocument::fromJson(content).object();
    const QJsonArray games = object[u"games"].toArray();
    if (object[u"version"].toInt() != kVersion || games.size() > kMostGames)
        return std::nullopt;

    StoredSession session{.games = {}, .view = object[u"view"].toString(), .flipped = object[u"flipped"].toBool()};
    for (const auto &game : games) {
        std::optional<KeptGame> kept = fromJson(game.toObject());
        if (!kept)
            return std::nullopt;
        session.games.push_back(std::move(*kept));
    }
    return session;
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
    if (failed < kMostFailedStarts) {
        // Without this number nobody would notice the next failure, so the file is not touched then.
        return replace(startsFile(), QByteArray::number(failed + 1));
    }
    const QString aside = file() + QStringLiteral(".skipped");
    QFile::remove(aside);
    if (!QFile::rename(file(), aside))
        QFile::remove(file());
    confirmStart();
    return false;
}

void SessionStore::confirmStart() const
{
    QFile::remove(startsFile());
}
