// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/game_review.h"

#include <cstddef>
#include <optional>

namespace core {

struct GameSummary
{
    // What went wrong in a weak move
    enum class Problem { LostMaterial, MissedMaterial, MissedMate, KingInDanger, SlowDevelopment };

    struct KeyMoment
    {
        enum class Kind {
            Mistake, // a weak move of the loser, after which the winner stood on a win until the end
            Turn, // the same after any other move
            MissedWin, // in a drawn game the move that gave away the most of a won position
        };

        Kind kind;
        std::size_t ply; // position after the move in the main line
        Color winner; // who stood on a win
    };

    struct Side
    {
        int moves = 0;
        int weakMoves = 0;
        std::optional<Problem> problem; // at least twice, and more often than any other
        int problemCount = 0;
    };

    std::optional<KeyMoment> keyMoment;
    Side white;
    Side black;
};

// Empty if the game is not finished or a position is missing.
std::optional<GameSummary> summarize(const Game &game, Evaluations evaluations);

} // namespace core
