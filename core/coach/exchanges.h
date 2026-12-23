// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Captures that only keep the balance, and offers to trade.
namespace core {

std::optional<Reason> findRecapture(const PlayedLine &line);
// Trade, or SimplifyingTrade for a player who is already winning with more material.
std::optional<Reason> findTrade(const PlayedLine &line, Standing after);
std::optional<Reason> findQueenTradeOffer(const PlayedLine &line);
std::optional<Reason> findCapture(const PlayedLine &line);

} // namespace core
