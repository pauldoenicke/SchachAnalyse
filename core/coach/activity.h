// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Pieces that get good places
namespace core {

// Knights and bishops on their original squares
int undevelopedPieces(const Position &position, Color player);

std::optional<Reason> findDevelopment(const PlayedLine &line);
std::optional<Reason> findRookPlace(const PlayedLine &line); // SeventhRank, OpenFile or HalfOpenFile
std::optional<Reason> findConnectedRooks(const PlayedLine &line);
std::optional<Reason> findDoubledRooks(const PlayedLine &line);
std::optional<Reason> findRookBehindPassedPawn(const PlayedLine &line);
// Directly in front of a passed pawn, for the king also one square further
std::optional<Reason> findStoppedPassedPawn(const PlayedLine &line);
// Before the endgame: the piece attacks at least two squares next to the king, and none before.
std::optional<Reason> findAimAtKing(const PlayedLine &line);
std::optional<Reason> findCentralKnight(const PlayedLine &line);

} // namespace core
