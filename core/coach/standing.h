// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/score.h"

namespace core {

// The score in the words of a chess player, from the worst to the best.
enum class Standing { Lost, Worse, Equal, Better, Won };

Standing standingOf(const Score &score, Color player);

} // namespace core
