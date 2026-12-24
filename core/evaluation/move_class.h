// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/score.h"
#include "core/rules/position.h"

#include <optional>
#include <vector>

namespace core {

enum class MoveClass { Theory, Brilliant, Great, Best, Excellent, Good, Inaccuracy, Mistake, Miss, Blunder };
constexpr int kMoveClassCount = 10;

// Is it worth saying that another move was better? Not for the tiny losses of an excellent move.
constexpr bool hadBetterMove(MoveClass moveClass)
{
    return moveClass >= MoveClass::Good;
}

// What the engine says about one position.
struct Evaluation
{
    Score score;
    std::vector<Move> line; // best continuation, empty at the end of the game
    std::optional<Score> alternative; // score of the second-best move
};

struct PlayedMove
{
    struct Previous
    {
        Position position; // before the move of the opponent
        Move move;
        Score score; // of that position
    };

    Position position; // before the move
    Move move;
    Evaluation before;
    Evaluation after;
    std::optional<Previous> previous = std::nullopt;
    std::optional<int> rating = std::nullopt;
    bool theory = false; // leads to a position in the opening list
};

// Expected points lost by the move, from 0 to 1. The engine's own choice never loses any.
double expectedPointsLost(const PlayedMove &played);

// Thresholds and special classes follow the public description by Chess.com:
// https://support.chess.com/en/articles/8572705
// docs/architecture.md explains the rules that are not public in detail.
MoveClass classify(const PlayedMove &played);

} // namespace core
