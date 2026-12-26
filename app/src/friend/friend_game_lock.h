// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "friend/stored_seat.h"
#include "game/running_game.h"

#include <QObject>
#include <QTimer>

class GameAnalysis;

// Decides about the lock of the whole app: during a game against a friend, in this or another window, there is no help
// of any kind. Also lets only one window at a time have a room, because one seat must not be held twice.
class FriendGameLock : public QObject
{
    Q_OBJECT

public:
    // folder is shared by all windows of the app. analysis has to live longer than this object.
    FriendGameLock(const QString &folder, GameAnalysis *analysis, QObject *parent = nullptr);

    // Phones never run the app twice, but they do not tell whether the process of a lock file is still the same: after
    // a while or a restart, its number belongs to another app. Without this, the app would stay locked then.
    static void forgetOthers(const QString &folder);

    // Whether the app can tell other windows about a game and store the seat
    bool isUsable() const;
    QString folder() const;
    // False if another window has a room.
    bool takeRoom();
    void leaveRoom();

    // About the game in this window. Counts at once.
    void setPlaying(bool playing);
    bool isPlaying() const { return playing_; }
    // Also true for a game that a crash has interrupted, until this window or another one takes it over.
    bool isPlayingElsewhere() const { return elsewhere_; }
    // The game that a crash has interrupted. Empty while its window is still there
    std::optional<StoredSeat> leftSeat() const;

    // Without the seat, the app would not be locked any more after a crash.
    bool canStoreSeat() const { return store_.canSave(); }
    // Only during a game in this window. Returns false if that was not possible.
    bool storeSeat(const StoredSeat &seat) const { return store_.save(seat); }

    // Looks at the other windows now. Otherwise that happens every second.
    void refresh();

signals:
    // Another window has begun or ended a game.
    void elsewhereChanged();
    // After every look at them
    void refreshed();

private:
    void look();
    void apply();

    const QString folder_;
    SeatStore store_;
    RunningGame room_; // a room of any kind
    RunningGame game_; // a running game in it
    GameAnalysis *const analysis_;
    QTimer timer_;
    bool playing_ = false;
    bool elsewhere_ = false;
};
