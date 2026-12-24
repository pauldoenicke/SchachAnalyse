// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/endgame_king.h"

#include "core/coach/pawns.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace core {

namespace {

constexpr int kEndgameMaterial = 8;

// King moves
int distance(Square a, Square b)
{
    return std::max(std::abs(a.file() - b.file()), std::abs(a.rank() - b.rank()));
}

// 0 for the four central squares, 3 at the edge
int distanceToCenter(Square square)
{
    const auto toMiddle = [](int value) { return value < 4 ? 3 - value : value - 4; };
    return std::max(toMiddle(square.file()), toMiddle(square.rank()));
}

bool isKingMove(const PlayedLine &line)
{
    return line.moved().piece.type == PieceType::King && !line.captured() && isEndgame(line.after());
}

} // namespace

bool isEndgame(const Position &position)
{
    return std::ranges::all_of(std::array{Color::White, Color::Black}, [&](Color color) {
        int material = 0;
        for (const PlacedPiece &placed : piecesOf(position, color)) {
            if (placed.piece.type == PieceType::Queen)
                return false;
            if (placed.piece.type != PieceType::Pawn)
                material += pieceValue(placed.piece.type);
        }
        return material <= kEndgameMaterial;
    });
}

std::optional<Reason> findKingSupportsPawn(const PlayedLine &line)
{
    if (!isKingMove(line))
        return std::nullopt;
    for (const PlacedPiece &pawn : piecesOf(line.after(), line.player())) {
        if (isPassed(line.after(), pawn) && distance(line.move().to, pawn.square) == 1
            && distance(line.move().from, pawn.square) > 1)
            return Reason{.motif = Motif::KingSupportsPawn, .player = line.player(), .pieces = {line.moved(), pawn}};
    }
    return std::nullopt;
}

std::optional<Reason> findKingHeadsForPawn(const PlayedLine &line)
{
    if (!isKingMove(line))
        return std::nullopt;
    Square king = line.move().to;
    for (std::size_t index = 1; index < line.continuation().size(); index += 2) {
        const Move &move = line.continuation()[index];
        if (move.from != king)
            continue;
        king = move.to;
        const std::optional<Piece> target = line.positions()[index].pieceAt(king);
        if (!target)
            continue;
        const PlacedPiece pawn{*target, king};
        const bool isCloser = distance(line.move().to, king) < distance(line.move().from, king);
        if (target->type != PieceType::Pawn || line.after().pieceAt(king) != target || !isCloser)
            return std::nullopt;
        return Reason{.motif = Motif::KingHeadsForPawn, .player = line.player(), .pieces = {line.moved(), pawn}};
    }
    return std::nullopt;
}

std::optional<Reason> findOpposition(const PlayedLine &line)
{
    const Square own = line.move().to;
    const Square other = line.after().kingSquare(line.opponent());
    const int files = std::abs(own.file() - other.file());
    const int ranks = std::abs(own.rank() - other.rank());
    const bool onlyPawns = std::ranges::all_of(std::array{Color::White, Color::Black}, [&](Color color) {
        return std::ranges::all_of(piecesOf(line.after(), color), [](const PlacedPiece &placed) {
            return placed.piece.type == PieceType::Pawn || placed.piece.type == PieceType::King;
        });
    });
    // The opponent must really have to move the king, not a pawn.
    const bool givesWay = !line.continuation().empty() && line.continuation().front().from == other;
    if (!isKingMove(line) || !onlyPawns || !givesWay || !((files == 0 && ranks == 2) || (files == 2 && ranks == 0)))
        return std::nullopt;
    return Reason{.motif = Motif::Opposition, .player = line.player(),
                  .pieces = {line.moved(), {{line.opponent(), PieceType::King}, other}}};
}

std::optional<Reason> findActiveKing(const PlayedLine &line)
{
    if (!isKingMove(line) || line.before().inCheck()
        || distanceToCenter(line.move().to) >= distanceToCenter(line.move().from))
        return std::nullopt;
    const std::vector<Position> &earlier = line.earlier();
    if (earlier.size() >= 3 && earlier[earlier.size() - 3].kingSquare(line.player()) != line.move().from)
        return std::nullopt;
    return Reason{.motif = Motif::ActiveKing, .player = line.player(), .pieces = {line.moved()}};
}

} // namespace core
