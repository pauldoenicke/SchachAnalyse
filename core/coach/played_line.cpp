// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/played_line.h"

#include "core/coach/loose_piece.h"

#include <algorithm>
#include <cstdlib>

namespace core {

namespace {

// Five moves of each side. The engine's line gets less reliable towards its end.
constexpr std::size_t kMaxPlies = 10;
// The threat must be carried out at the second opportunity at the latest, after one intermediate move.
constexpr std::size_t kThreatPlies = 4;
constexpr std::size_t kDangerousPlies = 5;

std::optional<PlacedPiece> capturedBy(const Position &before, const Move &move)
{
    if (const std::optional<Piece> piece = before.pieceAt(move.to))
        return PlacedPiece{*piece, move.to};
    const Square passed = Square::at(move.to.file(), move.from.rank());
    if (before.pieceAt(move.from)->type == PieceType::Pawn && move.from.file() != move.to.file())
        return PlacedPiece{*before.pieceAt(passed), passed};
    return std::nullopt;
}

} // namespace

PlayedLine::PlayedLine(std::span<const Position> earlier, const Move &move, std::span<const Move> continuation)
    : earlier_(earlier.begin(), earlier.end()), move_(move), captured_(capturedBy(before(), move)),
      withoutMove_(withTurnPassed(before()))
{
    positions_.push_back(*before().after(move));
    for (const Move &next : continuation.first(std::min(continuation.size(), kMaxPlies))) {
        const std::optional<Position> position = positions_.back().after(next);
        if (!position)
            break;
        continuation_.push_back(next);
        positions_.push_back(*position);
    }
    nextThreat_ = withTurnPassed(after());
    gain_ = gainAlong(positions_, earlier_, player());
}

bool PlayedLine::isCastling() const
{
    return before().pieceAt(move_.from)->type == PieceType::King && std::abs(move_.to.file() - move_.from.file()) == 2;
}

bool PlayedLine::isRecapture() const
{
    if (!captured_ || earlier_.size() < 2)
        return false;
    // Then a piece of the player stood there one move earlier.
    const std::optional<Piece> lost = earlier_[earlier_.size() - 2].pieceAt(move_.to);
    return lost && lost->color == player();
}

MaterialGain PlayedLine::gainByCapture() const
{
    if (isRecapture())
        return gain();
    const MaterialGain piece = gainOf(captured_->piece.type);
    const bool keepsPiece = piece.worth <= gain().worth + gain_.start - materialBalance(before(), player());
    return keepsPiece && exchangeGain(before(), move_) == piece.worth ? piece : gain();
}

bool PlayedLine::gainsFrom(std::size_t position) const
{
    const auto quiet = std::ranges::lower_bound(gain_.quiet, position);
    return gain_.gain.worth > 0 && quiet != gain_.quiet.end() && gain_.position <= *quiet;
}

bool PlayedLine::isTakenSoon() const
{
    for (std::size_t index = 0; index < std::min(continuation_.size(), kDangerousPlies); ++index) {
        if (continuation_[index].from == move_.to)
            return false;
        if (continuation_[index].to == move_.to)
            return true;
    }
    return false;
}

std::optional<std::size_t> PlayedLine::whenCaptured(Square attacker, Square target) const
{
    for (std::size_t index = 0; index < std::min(continuation_.size(), kThreatPlies); ++index) {
        const Move &move = continuation_[index];
        if (index % 2 == 1 && move.from == attacker && move.to == target)
            return index + 1;
        if (move.from == attacker || move.to == attacker || move.from == target || move.to == target)
            return std::nullopt;
    }
    return std::nullopt;
}

} // namespace core
