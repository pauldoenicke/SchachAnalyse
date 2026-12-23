// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// Combinations that win material. Each one is only reported if the player really takes the target in the
// engine's line, before anything else happens to it, and keeps the gain.
namespace core {

std::optional<Reason> findFork(const PlayedLine &line);
std::optional<Reason> findDiscoveredAttack(const PlayedLine &line);
std::optional<Reason> findSkewer(const PlayedLine &line);
std::optional<Reason> findRemovedDefender(const PlayedLine &line);
std::optional<Reason> findOverloadedDefender(const PlayedLine &line);
std::optional<Reason> findCapturedLoosePiece(const PlayedLine &line);

} // namespace core
