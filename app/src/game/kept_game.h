// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "game/game_file.h"

// A game of GameSession with everything that has to come back when the app is started again.
struct KeptGame
{
    core::Game game = core::Game();
    GameFile file = {};
    core::Game::NodeId current = core::Game::kStart;
    core::Game::NodeId lastPlayed = core::Game::kStart;
    bool isModified = false;
    bool isFriendGame = false;
    bool isReceived = false;
    // Still belongs to a room. SeatStore keeps it while it is running.
    bool isLive = false;
};
