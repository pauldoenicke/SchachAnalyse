// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/pawns.h"

#include "core/coach/activity.h"
#include "core/coach/loose_piece.h"

#include <algorithm>
#include <cstdlib>

namespace core {

namespace {

constexpr int kOpeningMoves = 10;
constexpr int kFightForCenterMoves = 20;

bool isPawnMove(const PlayedLine &line)
{
    return line.before().pieceAt(line.move().from)->type == PieceType::Pawn;
}

// No pawn of the opponent can stop it or capture it on its way.
bool isPassed(const Position &position, const PlacedPiece &pawn)
{
    if (pawn.piece.type != PieceType::Pawn)
        return false;
    const Color opponent = pawn.piece.color == Color::White ? Color::Black : Color::White;
    return std::ranges::none_of(piecesOf(position, opponent), [&](const PlacedPiece &other) {
        return other.piece.type == PieceType::Pawn && std::abs(other.square.file() - pawn.square.file()) <= 1
            && rankFor(pawn.piece.color, other.square) > rankFor(pawn.piece.color, pawn.square);
    });
}

bool isCentral(Square square)
{
    return square.file() >= 3 && square.file() <= 4 && square.rank() >= 3 && square.rank() <= 4;
}

int distance(Square a, Square b)
{
    return std::max(std::abs(a.file() - b.file()), std::abs(a.rank() - b.rank()));
}

} // namespace

std::optional<Reason> findPromotion(const PlayedLine &line)
{
    if (!line.move().promotion)
        return std::nullopt;
    return Reason{.motif = Motif::Promotion, .player = line.player(), .pieces = {line.moved()}};
}

std::optional<Reason> findPassedPawn(const PlayedLine &line)
{
    const PlacedPiece pawn = line.moved();
    if (!isPawnMove(line) || line.move().promotion || !isPassed(line.after(), pawn))
        return std::nullopt;
    if (line.isTakenSoon() || isLoose(line.after(), pawn.square))
        return std::nullopt;
    if (!isPassed(line.before(), {pawn.piece, line.move().from}))
        return Reason{.motif = Motif::NewPassedPawn, .player = line.player(), .pieces = {pawn}};
    if (rankFor(line.player(), pawn.square) < 4)
        return std::nullopt;
    return Reason{.motif = Motif::AdvancedPassedPawn, .player = line.player(), .pieces = {pawn}};
}

std::optional<Reason> findKingSupportsPawn(const PlayedLine &line)
{
    if (line.moved().piece.type != PieceType::King || !isEndgame(line.after()))
        return std::nullopt;
    for (const PlacedPiece &pawn : piecesOf(line.after(), line.player())) {
        if (isPassed(line.after(), pawn) && distance(line.move().to, pawn.square) == 1
            && distance(line.move().from, pawn.square) > 1) {
            return Reason{.motif = Motif::KingSupportsPawn, .player = line.player(), .pieces = {line.moved(), pawn}};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findCenterPawn(const PlayedLine &line)
{
    const Square to = line.move().to;
    if (!isPawnMove(line) || line.captured() || line.before().fullmoveNumber() > kOpeningMoves || !isCentral(to))
        return std::nullopt;
    return Reason{.motif = Motif::CenterPawn, .player = line.player(), .pieces = {line.moved()}};
}

std::optional<Reason> findCenterControl(const PlayedLine &line)
{
    if (!isPawnMove(line) || line.captured() || line.before().fullmoveNumber() > kFightForCenterMoves)
        return std::nullopt;
    for (const Square square : attackedSquares(line.after(), line.move().to)) {
        if (isCentral(square)) {
            return Reason{.motif = Motif::CenterControl, .player = line.player(), .pieces = {line.moved()}, .square = square};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findWingPawn(const PlayedLine &line)
{
    const Square to = line.move().to;
    if (!isPawnMove(line) || line.captured() || line.move().promotion || rankFor(line.player(), to) < 3
        || (to.file() >= 3 && to.file() <= 4))
        return std::nullopt;
    return Reason{.motif = Motif::WingPawn, .player = line.player(), .pieces = {line.moved()}};
}

std::optional<Reason> findOpenedLines(const PlayedLine &line)
{
    if (!isPawnMove(line) || line.before().fullmoveNumber() > kOpeningMoves)
        return std::nullopt;
    std::vector<PlacedPiece> pieces{line.moved()};
    for (const PlacedPiece &piece : piecesOf(line.after(), line.player())) {
        const bool looksFar = piece.piece.type == PieceType::Bishop || piece.piece.type == PieceType::Queen;
        if (looksFar && reach(line.before(), piece.square) == 0 && reach(line.after(), piece.square) > 0)
            pieces.push_back(piece);
    }
    if (pieces.size() != 2 && pieces.size() != 3)
        return std::nullopt;
    return Reason{.motif = pieces.size() == 2 ? Motif::OpenedLine : Motif::OpenedLines, .player = line.player(),
                  .pieces = pieces};
}

std::optional<Reason> findTakenSquare(const PlayedLine &line)
{
    if (!isPawnMove(line) || line.captured() || line.move().promotion)
        return std::nullopt;
    for (const Square square : attackedSquares(line.after(), line.move().to)) {
        // Only squares in the player's own half, where a piece of the opponent would be annoying.
        if (line.after().pieceAt(square) || rankFor(line.player(), square) > 3
            || !attackersOf(line.before(), square, line.player()).empty())
            continue;
        for (const PlacedPiece &piece : attackersOf(line.after(), square, line.opponent())) {
            if (piece.piece.type == PieceType::Knight || piece.piece.type == PieceType::Bishop) {
                return Reason{.motif = Motif::TakenSquare, .player = line.player(), .pieces = {line.moved(), piece},
                              .square = square};
            }
        }
    }
    return std::nullopt;
}

std::optional<Reason> findEscapeSquare(const PlayedLine &line)
{
    const Square king = line.after().kingSquare(line.player());
    const int file = line.move().from.file();
    const bool atEdge = file <= 1 || file >= 6;
    if (!isPawnMove(line) || !atEdge || rankFor(line.player(), king) != 0 || distance(line.move().from, king) != 1)
        return std::nullopt;
    const auto isFree = [&](const Position &position, Square square) {
        return !position.pieceAt(square) && attackersOf(position, square, line.opponent()).empty();
    };
    const std::vector<Square> around = attackedSquares(line.after(), king);
    const bool hadOne = std::ranges::any_of(around, [&](Square square) {
        return rankFor(line.player(), square) == 1 && isFree(line.before(), square);
    });
    if (hadOne || !isFree(line.after(), line.move().from))
        return std::nullopt;
    return Reason{.motif = Motif::EscapeSquare, .player = line.player(),
                  .pieces = {{{line.player(), PieceType::King}, king}}, .square = line.move().from};
}

} // namespace core
