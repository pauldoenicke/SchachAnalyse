// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <cstddef>
#include <span>
#include <vector>

namespace core {

// What one side has won in the end, compared piece by piece.
struct MaterialGain
{
    enum class Amount { None, Pawn, TwoPawns, MinorPiece, Exchange, Rook, Queen, Other };

    Amount amount = Amount::None;
    int pawns = 0; // worth in pawns

    bool operator==(const MaterialGain &) const = default;
};

// The whole piece
MaterialGain gainOf(PieceType type);

// Material on the board from the player's point of view, in pawns.
int materialBalance(const Position &position, Color player);

struct GainAlongLine
{
    MaterialGain gain;
    int start = 0; // balance that the gain is compared with
    std::size_t position = 0; // the first one in which the player is ahead
    std::vector<std::size_t> quiet; // positions in which no exchange is open
};

// What the player certainly wins on the way through these positions. Only positions count in which no exchange
// is open, and the smallest gain after the first one applies. earlier: positions before the line, the last one
// directly before it. If the player had more in one of them, he only takes back what he had lost.
GainAlongLine gainAlong(std::span<const Position> line, std::span<const Position> earlier, Color player);

} // namespace core
