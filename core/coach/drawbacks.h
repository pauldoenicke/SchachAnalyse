// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Damage by a weak move that does not cost material at once.
namespace core {

// The reply gives a check that would not have been possible without this pawn move in front of the king.
std::optional<Reason> findWeakenedKing(const PlayedLine &line);
// While the opponent still has a queen, the king has to stay in the center.
std::optional<Reason> findLostCastling(const PlayedLine &line);
// A developed piece moves again without need, although others wait at home and the best move would have
// developed one or castled. Only for games from the usual starting position.
std::optional<Reason> findLostTime(const PlayedLine &line, const PlayedLine &best);

} // namespace core
