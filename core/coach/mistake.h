// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/effects.h"
#include "core/coach/reason.h"
#include "core/evaluation/game_review.h"

#include <optional>
#include <vector>

// What was wrong with a move: the best reply shows what the player overlooked, the best move what he could have had.
namespace core {

// A move that was not played, with the continuation of the engine.
struct Alternative
{
    MoveInPosition first;
    std::vector<Move> continuation;
    Reason reason; // what it does
};

struct Mistake
{
    std::optional<Alternative> punishment; // how the opponent profits, with his best reply
    std::optional<Reason> drawback; // damage that no reply shows, only without a punishment
    Alternative better;
};

// Inaccuracy, mistake, miss or blunder
bool isWeak(MoveClass moveClass);

// Only short mates, and only if they come much faster than after the best move.
bool allowsMate(const Score &before, const Score &after, Color player);
// Also if the win is still there: whoever overlooks mate in one wants to know.
bool missesMate(const Score &before, const Score &after, Color player);

// line: the played move with the last positions before it. effects: what it does. usualStart: the game began with the
// standard position. The engine must know a best move.
Mistake findMistake(const PlayedLine &line, const Effects &effects, const Evaluation &before, const Evaluation &after,
                    MoveClass moveClass, bool usualStart);

} // namespace core
