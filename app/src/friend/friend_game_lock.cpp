// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/friend_game_lock.h"

#include "analysis/game_analysis.h"

FriendGameLock::FriendGameLock(const QString &folder, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), store_(folder), room_(folder + QStringLiteral("/open-rooms")), game_(folder + QStringLiteral("/running-games")),
      analysis_(analysis)
{
    connect(&timer_, &QTimer::timeout, this, &FriendGameLock::refresh);
    timer_.start(1000);
    look();
}

bool FriendGameLock::takeRoom()
{
    // First its own mark, then a look at the others: if two windows do that at the same moment, none gets a room.
    room_.setRunning(true);
    if (!room_.existsElsewhere())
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
