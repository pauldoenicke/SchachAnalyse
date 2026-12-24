// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/standing.h"

namespace core {

namespace {

// Limits in centipawns as in the usual symbols of chess books: = below 0.7 pawns, +- from 3 pawns
constexpr int kBetter = 70;
constexpr int kWon = 300;
constexpr int kShortMate = 4;

} // namespace

Standing standingOf(const Score &score, Color player)
{
    if (const Mate *mate = std::get_if<Mate>(&score))
        return mate->winner == player ? Standing::Won : Standing::Lost;
    const int white = std::get<Centipawns>(score).value;
    const int value = player == Color::White ? white : -white;
    return value >= kWon ? Standing::Won
        : value >= kBetter ? Standing::Better
        : value > -kBetter ? Standing::Equal
        : value > -kWon    ? Standing::Worse
                           : Standing::Lost;
}

bool isShortMate(const Score &score, Color winner)
{
    const Mate *mate = std::get_if<Mate>(&score);
    return mate && mate->winner == winner && mate->moves <= kShortMate;
}

} // namespace core
