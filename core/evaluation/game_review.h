// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/accuracy.h"
#include "core/evaluation/move_class.h"
#include "core/evaluation/opening_book.h"
#include "core/game/game.h"

#include <cstddef>
#include <optional>
#include <span>

namespace core {

// One entry per position of the main line, empty until the engine has evaluated it.
using Evaluations = std::span<const std::optional<Evaluation>>;

// Whether every position is evaluated.
bool isComplete(Evaluations evaluations);

struct MoveReview
{
    MoveClass moveClass;
    double loss; // expected points, from 0 to 1
    double accuracy; // from 0 to 100
};

// Known without an engine if the game has ended on the board in this position.
std::optional<Evaluation> evaluationAtEnd(const Game &game, Game::NodeId id);

// ply: position after the move in the main line, from 1. Empty if the game is not finished, or if one of the
// positions is missing. Besides those before and after the move, the one before the previous move is needed.
std::optional<MoveReview> reviewMove(const Game &game, std::size_t ply, Evaluations evaluations);

// Empty if the game is not finished or a position is missing.
GameAccuracy reviewAccuracy(const Game &game, Evaluations evaluations);

// The last named position on the way to this one.
std::optional<Opening> openingAt(const Game &game, Game::NodeId id);

} // namespace core
