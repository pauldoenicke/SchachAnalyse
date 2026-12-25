// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/rules/time_control.h"

#include <QString>

#include <optional>

namespace room {

enum class ColorChoice { White, Black, Random };

// What the creator of a room decides. It stays the same for all games in it.
struct RoomTerms
{
    // Of whoever joins first, so of the creator. In every further game the players change colors.
    ColorChoice firstColor = ColorChoice::Random;
    std::optional<TimeControl> timeControl = std::nullopt; // Without it, the game has no clock.
    bool fairPlayChecks = true;
    // PGN from writePresentedGame(). Then the room is for presenting this game, and nobody plays in it.
    QString presentedGame = {};
};

} // namespace room
