// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/mistake.h"
#include "core/coach/reason.h"
#include "core/evaluation/game_review.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace core {

// How the game goes on after a good move that says little by itself, with the point of that move.
struct NextStep
{
    std::optional<MoveInPosition> reply; // before a move of the player, empty if the reply itself is the step
    Alternative move;
};

// Why a move is good or bad, as data. app/src/coach/ puts it into words.
struct MoveExplanation
{
    MoveClass moveClass;
    MoveInPosition played;
    std::optional<Opening> opening = {}; // only for theory, if the position has a name
    // What the move does and, for a weak move, what is wrong with it. Together with punishment at most two, for the
    // only good move three. Empty if the opening or the missed mate says enough.
    std::vector<Reason> reasons = {};
    std::optional<Alternative> punishment = {}; // how the opponent profits from a weak move, with his best reply
                                                // and what that leads to, at once or some moves later
    std::optional<NextStep> next = {}; // the reply if the player is lost, otherwise his own next move after the best reply
    std::optional<Alternative> better = {}; // for every weak move, and for others that allow or miss a mate
};

// ply and evaluations as for reviewMove(). Empty if the game is not finished or a position is missing.
std::optional<MoveExplanation> explainMove(const Game &game, std::size_t ply, Evaluations evaluations);

} // namespace core
