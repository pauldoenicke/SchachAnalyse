// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Checks, mates and castling
namespace core {

std::optional<Move> mateInOne(const Position &position);

std::optional<Reason> findMate(const PlayedLine &line); // Checkmate or BackRankMate
std::optional<Reason> findCheck(const PlayedLine &line); // DoubleCheck, DiscoveredCheck or Check
std::optional<Reason> findCheckAnswer(const PlayedLine &line); // how the player leaves a check
std::optional<Reason> findCastling(const PlayedLine &line);
// Every reply costs the opponent the right to castle.
std::optional<Reason> findKingLosesCastling(const PlayedLine &line);

} // namespace core
