// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// What pawn moves do
namespace core {

// From 0 on the player's first rank to 7
int rankFor(Color player, Square square);
// Is this a pawn that no pawn of the opponent can stop or capture on its way?
bool isPassed(const Position &position, const PlacedPiece &piece);

std::optional<Reason> findPromotion(const PlayedLine &line);
// A pawn that the opponent may take for nothing. In a lost position, only if he does.
std::optional<Reason> findOfferedPawn(const PlayedLine &line);
std::optional<Reason> findPassedPawn(const PlayedLine &line); // NewPassedPawn or AdvancedPassedPawn
std::optional<Reason> findCenterPawn(const PlayedLine &line);
std::optional<Reason> findCenterControl(const PlayedLine &line);
// Towards the king of the opponent, while the own king is somewhere else
std::optional<Reason> findPawnStorm(const PlayedLine &line);
std::optional<Reason> findOpenedLines(const PlayedLine &line);
std::optional<Reason> findPawnLever(const PlayedLine &line);
std::optional<Reason> findTakenSquare(const PlayedLine &line);
// Only if a rook or queen of the opponent could give check on the first rank of the player.
std::optional<Reason> findEscapeSquare(const PlayedLine &line);

} // namespace core
