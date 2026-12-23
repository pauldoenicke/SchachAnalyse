// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>
#include <vector>

// What one of the two sides gets out of the next moves of a line. One line alone proves little: a passed pawn that
// arises after the best move as well does not explain why another one was worse. So both lines have to be compared.
namespace core {

// The most important first, each at most once. side: who profits, the player or the opponent.
std::vector<Reason> consequencesOf(const PlayedLine &line, Color side);

// In pawns, compared with the last positions before the line
int worthWonIn(const PlayedLine &line, Color side);

// Two pawns of the player on one file that were not there before
std::optional<Reason> findDoubledPawns(const PlayedLine &line);

} // namespace core
