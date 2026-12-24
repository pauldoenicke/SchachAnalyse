// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Quiet moves whose point is the next move
namespace core {

// Castling is not possible yet, but will be with the next move.
std::optional<Reason> findPreparedCastling(const PlayedLine &line);
// The piece or pawn protects the square to which another pawn advances within the next three moves, and the opponent
// attacks that square.
std::optional<Reason> findSupportedAdvance(const PlayedLine &line);
// The next move of the line was illegal before this one and does not need the reply.
std::optional<Reason> findPreparation(const PlayedLine &line);
// The same piece goes on to a square that it could not reach at once, with one of the next three moves.
std::optional<Reason> findRoute(const PlayedLine &line);
// What the engine plays next
std::optional<Reason> findPlan(const PlayedLine &line);

} // namespace core
