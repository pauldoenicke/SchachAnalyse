// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Where pieces stand and how much they reach.
namespace core {

// From 0 on the player's first rank to 7
int rankFor(Color player, Square square);
// Squares the piece attacks that are not taken by its own side.
int reach(const Position &position, Square square);
// No queens, and at most a rook and a minor piece on each side
bool isEndgame(const Position &position);
// Knights and bishops on their original squares
int undevelopedPieces(const Position &position, Color player);

std::optional<Reason> findDevelopment(const PlayedLine &line);
std::optional<Reason> findActiveKing(const PlayedLine &line);
std::optional<Reason> findRookPlace(const PlayedLine &line); // SeventhRank, OpenFile, HalfOpenFile or RookBehindPawn
std::optional<Reason> findConnectedRooks(const PlayedLine &line);
std::optional<Reason> findMoreActivity(const PlayedLine &line);

} // namespace core
