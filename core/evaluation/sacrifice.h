// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <span>

namespace core {

// Worth in pawns. The king has none.
int pieceValue(PieceType type);

// Material that the side to move can win at once by captures and promotions, in pawns. 0 if there is none.
int winnableMaterial(const Position &position);

// Material that a move wins immediately, in pawns: what it captures minus what the opponent can win by
// capturing next, including all further captures. Negative if it loses material.
int materialGain(const Position &position, const Move &move);

// Does the move offer a piece? The opponent must be able to win at least the difference between a rook and a
// minor piece, and more than all pawns in return. Pawns and promotions do not count, and neither does a piece that
// no move could have saved. The offered piece need not be the one that moves.
bool offersPiece(const Position &position, const Move &move);

// Does the opponent take the offered piece at once in this line, and does the player get the material back
// within the next moves? Then the offer was only a sham. Taking a smaller piece instead does not count.
bool regainsMaterial(const Position &position, const Move &move, std::span<const Move> line);

} // namespace core
