// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// What pawn moves do, and what helps passed pawns.
namespace core {

std::optional<Reason> findPromotion(const PlayedLine &line);
std::optional<Reason> findPassedPawn(const PlayedLine &line); // NewPassedPawn or AdvancedPassedPawn
std::optional<Reason> findKingSupportsPawn(const PlayedLine &line);
std::optional<Reason> findCenterPawn(const PlayedLine &line);
std::optional<Reason> findCenterControl(const PlayedLine &line);
std::optional<Reason> findWingPawn(const PlayedLine &line);
std::optional<Reason> findOpenedLines(const PlayedLine &line); // OpenedLine or OpenedLines
std::optional<Reason> findTakenSquare(const PlayedLine &line);
std::optional<Reason> findEscapeSquare(const PlayedLine &line);

} // namespace core
