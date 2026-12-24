// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/rules/mating_material.h"

#include <array>

namespace core {

bool hasMatingMaterial(const Position &position, Color color)
{
    struct Pieces
    {
        std::array<int, 6> count = {}; // by PieceType
        int of(PieceType type) const { return count[static_cast<std::size_t>(type)]; }
    };
    Pieces own;
    Pieces other;
    std::array<bool, 2> bishopsOn = {}; // dark and light squares, both sides
    for (std::uint8_t index = 0; index < 64; ++index) {
        const Square square{index};
        const std::optional<Piece> piece = position.pieceAt(square);
        if (!piece)
            continue;
        ++(piece->color == color ? own : other).count[static_cast<std::size_t>(piece->type)];
        if (piece->type == PieceType::Bishop)
            bishopsOn[static_cast<std::size_t>((square.file() + square.rank()) % 2)] = true;
    }

    if (own.of(PieceType::Pawn) || own.of(PieceType::Rook) || own.of(PieceType::Queen))
        return true;
    const int minorPieces = own.of(PieceType::Knight) + own.of(PieceType::Bishop);
    if (minorPieces == 0)
        return false;
    // A piece of the opponent has to block the last square of the king.
    if (own.of(PieceType::Knight)) {
        return minorPieces > 1 || other.of(PieceType::Pawn) || other.of(PieceType::Knight)
            || other.of(PieceType::Bishop) || other.of(PieceType::Rook);
    }
    return (bishopsOn[0] && bishopsOn[1]) || other.of(PieceType::Pawn) || other.of(PieceType::Knight);
}

} // namespace core
