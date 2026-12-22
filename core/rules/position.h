// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/ending.h"
#include "core/rules/move.h"
#include "core/rules/piece.h"
#include "core/rules/square.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace core {

struct FenResult;
FenResult readFen(std::string_view text);

// Immutable, always valid position. Copies share their content and cost next to nothing.
// It does not know earlier positions, so Game counts repetitions.
// Do not create global variables of this type: the tables of the library are only built at program start.
class Position
{
public:
    // Standard starting position
    Position();
    // No move operations, so that no empty position is ever left behind.
    Position(const Position &) = default;
    Position &operator=(const Position &) = default;

    Color sideToMove() const;
    // Empty for an unoccupied or invalid square.
    std::optional<Piece> pieceAt(Square square) const;
    Square kingSquare(Color color) const;
    // Half-moves since the last pawn move or capture
    int halfmoveClock() const;
    int fullmoveNumber() const;

    bool inCheck() const;
    std::vector<Move> legalMoves() const;
    // Empty if the move is not legal.
    std::optional<Position> after(const Move &move) const;

    // Everything except FivefoldRepetition
    Ending ending() const;
    // Equal in terms of the repetition rule, so without the counters.
    bool repeats(const Position &other) const;

    // Contains the en passant square only if the capture is really possible.
    std::string fen() const;

private:
    struct State;
    friend FenResult readFen(std::string_view text);

    explicit Position(std::shared_ptr<const State> state);
    // Only for checked input: board without counters, exactly one king per side.
    Position(const std::string &board, int halfmoveClock, int fullmoveNumber);
    bool canCaptureKing() const;
    bool hasImpossibleCheck() const;

    std::shared_ptr<const State> state_;
};

} // namespace core
