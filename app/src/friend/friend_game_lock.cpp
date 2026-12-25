// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/friend_game_lock.h"

#include "analysis/game_analysis.h"

#include <QDir>
#include <QFileInfo>

namespace {

const auto kOpenRooms = QStringLiteral("/open-rooms");
const auto kRunningGames = QStringLiteral("/running-games");

} // namespace

FriendGameLock::FriendGameLock(const QString &folder, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), folder_(folder), store_(folder), room_(folder + kOpenRooms), game_(folder + kRunningGames),
      analysis_(analysis)
{
    connect(&timer_, &QTimer::timeout, this, &FriendGameLock::refresh);
    timer_.start(1000);
    look();
}

void FriendGameLock::forgetOthers(const QString &folder)
{
    for (const QString &marks : {folder + kOpenRooms, folder + kRunningGames})
        QDir(marks).removeRecursively();
}

bool FriendGameLock::isUsable() const
{
    return std::ranges::all_of(QStringList{folder_, folder_ + kOpenRooms, folder_ + kRunningGames}, [](const QString &folder) {
        return QDir().mkpath(folder) && QFileInfo(folder).isWritable();
    });
}

QString FriendGameLock::folder() const
{
    return QDir::toNativeSeparators(folder_);
}

bool FriendGameLock::takeRoom()
{
    // First its own mark, then a look at the others: if two windows do that at the same moment, none gets a room.
    if (room_.setRunning(true) && !room_.existsElsewhere())
        return true;
    room_.setRunning(false);
    return false;
}

void FriendGameLock::leaveRoom()
{
    room_.setRunning(false);
}

void FriendGameLock::setPlaying(bool playing)
{
    if (playing == playing_)
        return;
    playing_ = playing;
    elsewhere_ = false; // It may have been the seat that this window has just taken over.
    // The others must never see a stored seat without its owner.
    if (!playing)
        store_.remove();
    game_.setRunning(playing);
    apply();
}

std::optional<StoredSeat> FriendGameLock::leftSeat() const
{
    return playing_ || game_.existsElsewhere() ? std::nullopt : store_.load();
}

void FriendGameLock::refresh()
{
    look();
    emit refreshed();
}

void FriendGameLock::look()
{
    // Nobody else can play during a game in this window.
    const bool elsewhere = !playing_ && (game_.existsElsewhere() || store_.load());
    if (elsewhere == elsewhere_)
        return;
    elsewhere_ = elsewhere;
    apply();
    emit elsewhereChanged();
}

void FriendGameLock::apply()
{
    analysis_->setLocked(playing_ || elsewhere_);
}
