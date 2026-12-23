// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <cstddef>
#include <span>
#include <vector>

namespace core {

// What one side has won in the end, compared piece by piece. Negative numbers were given in return: a rook and
// minus one knight is a rook for a knight.
struct MaterialGain
{
    int worth = 0; // in pawns, never negative
    // All 0 with a worth above 0 if the line ends in the middle of an exchange.
    int pawns = 0;
    int knights = 0;
    int bishops = 0;
    int rooks = 0;
    int queens = 0;

    bool operator==(const MaterialGain &) const = default;
};

// The whole piece
MaterialGain gainOf(PieceType type);

// Material on the board from the player's point of view, in pawns.
int materialBalance(const Position &position, Color player);

struct GainAlongLine
{
    MaterialGain gain;
    int start = 0; // balance before the exchange in which the line begins, which the gain is compared with
    std::size_t position = 0; // the first one in which the player is ahead
    std::vector<std::size_t> quiet = {}; // positions in which no exchange is open
};

// What the player certainly wins on the way through these positions. Only positions count in which no exchange
// is open, and the smallest gain after the first one applies. earlier: positions before the line, the last one
// directly before it. If the player had more in one of them, he only takes back what he had lost. The gain itself only
// counts what is captured in the line and in an exchange that is still running.
GainAlongLine gainAlong(std::span<const Position> line, std::span<const Position> earlier, Color player);

// The most that the side wins until this position of the line and then keeps until its end, although something may be
// attacked all the time on the way there. A long line of the engine shows by itself that nobody can take back.
// position: directly after the move that decides.
GainAlongLine lastingGain(std::span<const Position> line, std::span<const Position> earlier, Color side, std::size_t until);

} // namespace core
