// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/recent_games.h"

#include "friend/friend_game.h"
#include "game/game_session.h"
#include "load/game_loader.h"
#include "search/game_text.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QUrlQuery>

#include <algorithm>

namespace {

constexpr qsizetype kMaxGames = 8;
const QString kKey = QStringLiteral("load/recentGames");

// The same for every way to write it. Only the folder, because a link keeps its own name.
QUrl addressOf(const QUrl &file)
{
    const QFileInfo info(file.toLocalFile());
    const QString folder = info.canonicalPath();
    return folder.isEmpty() ? file : QUrl::fromLocalFile(QDir(folder).filePath(info.fileName()));
}

// With the name, the game is found even if Chess.com does not tell who played it.
QUrl addressOf(const GameSummary &game)
{
    QUrl link = game.link();
    link.setQuery(QUrlQuery{{QStringLiteral("username"), game.player().name}});
    return link;
}

} // namespace

RecentGames::RecentGames(GameSession *session, GameLoader *loader, FriendGame *friendGame, QObject *parent)
    : QObject(parent), loader_(loader), entries_(stored())
{
    connect(loader, &GameLoader::fileRead, this, [this](const QUrl &file) { add({addressOf(file)}); });
    connect(loader, &GameLoader::onlineGameRead, this, [this](const GameSummary &game) {
        add({addressOf(game), tr("%1 – %2, %3", "White, Black, date")
                                  .arg(game.white.name, game.black.name, dateText(game.endTime.toLocalTime().date()))});
    });
    connect(friendGame, &FriendGame::gameKept, this, [this](const QUrl &file) { add({addressOf(file)}); });
    // Saving under a new name as well
    connect(session, &GameSession::fileChanged, this, [this, session] {
        if (!session->file().url.isEmpty())
            add({addressOf(session->file().url)});
    });
}

RecentGames *RecentGames::create(QQmlEngine *engine, QJSEngine *)
{
    return new RecentGames(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"),
                           engine->singletonInstance<GameLoader *>("SchachAnalyse", "GameLoader"),
                           engine->singletonInstance<FriendGame *>("SchachAnalyse", "FriendGame"));
}

QStringList RecentGames::names() const
{
    QStringList names;
    for (const Entry &entry : entries_) {
        if (!entry.address.isLocalFile()) {
            names << entry.players;
            continue;
        }
        const QFileInfo file(entry.address.toLocalFile());
        const auto alike = std::ranges::count_if(entries_, [&file](const Entry &other) {
            const QFileInfo otherFile(other.address.toLocalFile());
            return otherFile.fileName() == file.fileName() && otherFile.dir().dirName() == file.dir().dirName();
        });
        const QString folder = file.dir().dirName();
        names << tr("%1 (%2)", "name of a file, its folder")
                     .arg(file.fileName(), alike > 1 || folder.isEmpty() ? QDir::toNativeSeparators(file.path()) : folder);
    }
    // A name can contain line breaks.
    return names.replaceInStrings(QRegularExpression(QStringLiteral("[\\x00-\\x1f]")), QStringLiteral(" "));
}

void RecentGames::refresh()
{
    const QList<Entry> entries = stored();
    if (entries == entries_)
        return;
    entries_ = entries;
    emit changed();
}

void RecentGames::open(int row)
{
    if (row < 0 || row >= entries_.size())
        return;
    const Entry entry = entries_[row];
    if (!entry.address.isLocalFile()) {
        loader_->loadText(entry.address.toString(QUrl::FullyEncoded));
        return;
    }
    const QFileInfo file(entry.address.toLocalFile());
    if (file.exists()) {
        loader_->loadFile(entry.address);
        return;
    }
    QList<Entry> entries = stored();
    entries.removeAll(entry);
    store(entries);
    loader_->fail(tr("Die Datei „%1“ gibt es im Ordner „%2“ nicht mehr. Sie steht nun auch nicht mehr in der Liste. "
                     "Falls sie nur verschoben wurde, öffne sie an ihrem neuen Ort.")
                      .arg(file.fileName(), QDir::toNativeSeparators(file.path())));
}

void RecentGames::clear()
{
    store({});
}

QList<RecentGames::Entry> RecentGames::stored()
{
    QSettings settings;
    QList<Entry> entries;
    const int count = settings.beginReadArray(kKey);
    for (int i = 0; i < count && entries.size() < kMaxGames; ++i) {
        settings.setArrayIndex(i);
        const Entry entry{settings.value("address").toUrl(), settings.value("players").toString()};
        if (entry.address.isLocalFile() || !entry.players.isEmpty())
            entries << entry;
    }
    return entries;
}

void RecentGames::add(const Entry &entry)
{
    QList<Entry> entries = stored();
    entries.removeIf([&entry](const Entry &known) { return known.address == entry.address; });
    entries.prepend(entry);
    entries.resize(std::min(entries.size(), kMaxGames));
    store(entries);
}

void RecentGames::store(const QList<Entry> &entries)
{
    QSettings settings;
    settings.remove(kKey);
    settings.beginWriteArray(kKey, static_cast<int>(entries.size()));
    for (int i = 0; i < entries.size(); ++i) {
        settings.setArrayIndex(i);
        settings.setValue("address", entries[i].address);
        if (!entries[i].players.isEmpty())
            settings.setValue("players", entries[i].players);
    }
    settings.endArray();
    // Other windows may look at any time.
    settings.sync();
    entries_ = entries;
    emit changed();
}
