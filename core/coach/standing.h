// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/score.h"

namespace core {

// The score in the words of a chess player, from the worst to the best.
enum class Standing { Lost, Worse, Equal, Better, Won };

Standing standingOf(const Score &score, Color player);

// Mate in so few moves that a human can follow it. A longer one only means that the game is won.
bool isShortMate(const Score &score, Color winner);

} // namespace core
