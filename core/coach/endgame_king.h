// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// In the endgame, the king joins in.
namespace core {

// No queens, and at most a rook and a minor piece on each side
bool isEndgame(const Position &position);

std::optional<Reason> findKingSupportsPawn(const PlayedLine &line);
std::optional<Reason> findKingHeadsForPawn(const PlayedLine &line);
// Only kings and pawns, one square between the kings on a file or rank
std::optional<Reason> findOpposition(const PlayedLine &line);
// Not again if the king has already moved the time before.
std::optional<Reason> findActiveKing(const PlayedLine &line);

} // namespace core
