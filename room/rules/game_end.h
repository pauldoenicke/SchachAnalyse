// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <optional>

namespace room {

enum class EndReason {
    // By itself on the board
    Checkmate,
    Stalemate,
    InsufficientMaterial,
    SeventyFiveMoves,
    FivefoldRepetition,
    // Claimed by the player to move
    FiftyMoves,
    ThreefoldRepetition,
    // By the players
    DrawAgreement,
    Resignation,
    Time,
    Abandoned, // The loser was away for too long. Without a loser, both were, or the device of the host was asleep.
    Aborted, // Somebody resigned, left or was away before both had made a move. Has neither loser nor result.
};

struct GameEnd
{
    EndReason reason;
    // Set exactly if the reason concerns one of the two. Out of time does not always mean lost, see resultOf().
    std::optional<core::Color> loser = std::nullopt;

    bool operator==(const GameEnd &) const = default;
};

int movesPlayed(const core::Game &game);
// Before that, nobody can lose except by time.
bool haveBothMoved(const core::Game &game);
const core::Position &lastPosition(const core::Game &game);

// Has the last move ended the game by itself?
std::optional<GameEnd> endOnBoard(const core::Game &game);
// What the player to move may claim right now. Empty if nothing.
std::optional<GameEnd> claimableDraw(const core::Game &game);

// Out of time or away is a draw if the opponent has too little material to win. Without a loser, it stays open after
// Abandoned and Aborted.
core::Result resultOf(const GameEnd &end, const core::Position &last);

// Is that a possible state of this game? Whether somebody has resigned cannot be seen on the board, but a wrong mate
// or a missing end can.
bool isPossibleEnd(const std::optional<GameEnd> &end, const core::Game &game, bool hasClock);

} // namespace room
