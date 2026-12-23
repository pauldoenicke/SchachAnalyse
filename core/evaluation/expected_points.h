// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/score.h"

#include <optional>

namespace core {

// Points that a player with this rating can expect, from 0 (certain loss) to 1 (certain win).
// Mate is always 0 or 1, no matter how many moves it takes.
//
// Chess.com describes this model but keeps its formula secret:
// https://support.chess.com/en/articles/8572705
// The logistic curve comes from Lichess, whose slope was fitted to games of players above 2300. The author
// also reports a slope of about 0.002 for weak and 0.0038 for the strongest players:
// https://github.com/lichess-org/lila/pull/11148
// Without a rating, the curve of Lichess applies unchanged.
double expectedPoints(const Score &score, Color player, std::optional<int> rating = std::nullopt);

} // namespace core
