// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"

#include <optional>

// What the player threatens after the move, and what the opponent threatened before it. Both are found out by
// giving the same side two moves in a row.
namespace core {

std::optional<Reason> findAvertedMate(const PlayedLine &line);
std::optional<Reason> findMateThreat(const PlayedLine &line);
std::optional<Reason> findPin(const PlayedLine &line);
std::optional<Reason> findAttackOnPinnedPiece(const PlayedLine &line);
// Threat, CaptureThreat, DoubleThreat or SeveralThreats: the player could win material there with the next move, and could not
// before.
std::optional<Reason> findThreat(const PlayedLine &line);
std::optional<Reason> findInterference(const PlayedLine &line);
std::optional<Reason> findEscapedAttack(const PlayedLine &line);
// The piece in front or behind has moved, and the attacker is still there.
std::optional<Reason> findReleasedPin(const PlayedLine &line);
std::optional<Reason> findProtection(const PlayedLine &line);
// The other piece had no protection at all, although nobody attacks it yet.
std::optional<Reason> findCoveredPiece(const PlayedLine &line);
std::optional<Reason> findBlockedAttack(const PlayedLine &line);

} // namespace core
