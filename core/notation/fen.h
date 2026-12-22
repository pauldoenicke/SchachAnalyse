// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <optional>
#include <string_view>

namespace core {

enum class FenError {
    None,
    WrongFieldCount, // Pieces, side to move, castling and en passant are required, the counters are optional.
    InvalidPlacement, // not eight ranks of eight squares, or an unknown character
    MissingKing,
    TooManyKings, // more than one per side
    PawnOnLastRank, // pawn on the first or eighth rank
    TooManyPieces, // more pieces than the missing pawns could have become by promotion
    InvalidSideToMove,
    InvalidCastling,
    Chess960Castling, // rights given as file letters such as HAha
    ImpossibleCastling, // King or rook is not on its original square.
    InvalidEnPassant,
    ImpossibleEnPassant, // The double step cannot have been the last move.
    InvalidCounter,
    OpponentInCheck, // The side to move could capture the king.
    ImpossibleCheck, // No single move can lead to these checks, for example by two knights.
};

struct FenResult
{
    std::optional<Position> position;
    FenError error = FenError::None;
};

FenResult readFen(std::string_view text);

} // namespace core
