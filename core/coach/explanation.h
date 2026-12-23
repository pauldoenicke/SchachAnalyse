// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/reason.h"
#include "core/evaluation/game_review.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace core {

// A move that was not played, with the continuation of the engine.
struct Alternative
{
    MoveInPosition first;
    std::vector<Move> continuation;
    Reason reason; // what it does
};

// Why a move is good or bad, as data. app/src/coach/ puts it into words.
struct MoveExplanation
{
    MoveClass moveClass;
    MoveInPosition played;
    std::optional<Opening> opening; // only for theory, if the position has a name
    // What the move does and, for a weak move, what is wrong with it. Together with punishment at most two.
    std::vector<Reason> reasons;
    std::optional<Alternative> punishment; // how the opponent profits from a weak move
    std::optional<Alternative> better; // for every weak move, and for others that allow or miss a mate
};

// Inaccuracy, mistake, miss or blunder
bool isWeak(MoveClass moveClass);

// ply and evaluations as for reviewMove(). Empty if the game is not finished or a position is missing.
std::optional<MoveExplanation> explainMove(const Game &game, std::size_t ply, Evaluations evaluations);

} // namespace core
