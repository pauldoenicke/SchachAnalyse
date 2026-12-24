// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/attacks.h"
#include "core/coach/material_gain.h"

#include <optional>
#include <span>
#include <vector>

namespace core {

// A move with everything that proves what it does: the positions before it and the engine's continuation.
class PlayedLine
{
public:
    // earlier: the last positions before the move, oldest first, at least the one directly before it.
    // The move must be legal. The continuation ends before its first illegal move.
    PlayedLine(std::span<const Position> earlier, const Move &move, std::span<const Move> continuation);

    const Position &before() const { return earlier_.back(); }
    const Position &after() const { return positions_.front(); }
    const Move &move() const { return move_; }
    Color player() const { return before().sideToMove(); }
    Color opponent() const { return after().sideToMove(); }
    // The piece on its new square, so after a promotion the new one.
    PlacedPiece moved() const { return {*after().pieceAt(move_.to), move_.to}; }
    // The same piece as it was before a promotion
    PlacedPiece capturer() const { return {*before().pieceAt(move_.from), move_.to}; }
    // Also en passant
    std::optional<PlacedPiece> captured() const { return captured_; }
    bool isCastling() const;
    // Has the opponent just captured on this square himself?
    bool isRecapture() const;

    // The last positions before the move, oldest first
    const std::vector<Position> &earlier() const { return earlier_; }
    // Starts with the reply of the opponent. Moves with an even index are his.
    const std::vector<Move> &continuation() const { return continuation_; }
    // The first one is after(), then one after each move of the continuation.
    const std::vector<Position> &positions() const { return positions_; }

    // The opponent had the move instead. Empty if the player was in check.
    const std::optional<Position> &withoutMove() const { return withoutMove_; }
    // The player may move again at once. Empty if the opponent is in check.
    const std::optional<Position> &nextThreat() const { return nextThreat_; }

    MaterialGain gain() const { return gain_.gain; } // for the player
    // The same for a capture, named after the captured piece if the player keeps its worth.
    MaterialGain gainByCapture() const;
    // The same with the position in which the player gets ahead
    const GainAlongLine &gainAlongLine() const { return gain_; }
    // Is the player ahead as soon as the exchange in this position is over?
    bool gainsFrom(std::size_t position) const;
    // Does the opponent take the moved piece on its new square within his next three moves?
    bool isTakenSoon() const;
    // The position in which this piece has captured on the target, if neither of them moves before. Empty if that
    // does not happen in the next two moves of the player.
    std::optional<std::size_t> whenCaptured(Square attacker, Square target) const;

private:
    std::vector<Position> earlier_;
    Move move_;
    std::vector<Move> continuation_;
    std::vector<Position> positions_;
    std::optional<PlacedPiece> captured_;
    std::optional<Position> withoutMove_;
    std::optional<Position> nextThreat_;
    GainAlongLine gain_;
};

} // namespace core
