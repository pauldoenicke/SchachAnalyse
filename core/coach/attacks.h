// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <optional>
#include <vector>

// Which pieces look at which squares, no matter whose turn it is and whether a move there would be legal.
namespace core {

struct PlacedPiece
{
    Piece piece;
    Square square;

    bool operator==(const PlacedPiece &) const = default;
};

std::vector<PlacedPiece> piecesOf(const Position &position, Color color);

// Squares that the piece attacks or protects. Empty without a piece.
std::vector<Square> attackedSquares(const Position &position, Square from);
bool attacks(const Position &position, Square from, Square target);

// Pieces of this color that attack or protect the square.
std::vector<PlacedPiece> attackersOf(const Position &position, Square target, Color by);

// The next piece on the same line behind the attacked one. Only bishops, rooks and queens look that far.
std::optional<PlacedPiece> pieceBehind(const Position &position, Square attacker, Square attacked);

// The same position with the other side to move, which shows what that side could do. Impossible in check.
std::optional<Position> withTurnPassed(const Position &position);

} // namespace core
