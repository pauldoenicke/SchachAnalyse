// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/activity.h"

#include "core/coach/endgame_king.h"
#include "core/coach/loose_piece.h"
#include "core/coach/pawns.h"

#include <algorithm>

namespace core {

namespace {

constexpr int kDevelopingMoves = 20;

bool isAtHome(const PlacedPiece &placed)
{
    if (rankFor(placed.piece.color, placed.square) != 0)
        return false;
    const int file = placed.square.file();
    return placed.piece.type == PieceType::Knight ? file == 1 || file == 6
                                                  : placed.piece.type == PieceType::Bishop && (file == 2 || file == 5);
}

bool hasPawnOnFile(const Position &position, Color color, int file)
{
    for (int rank = 1; rank < 7; ++rank) {
        if (position.pieceAt(Square::at(file, rank)) == Piece{color, PieceType::Pawn})
            return true;
    }
    return false;
}

} // namespace

int undevelopedPieces(const Position &position, Color player)
{
    return static_cast<int>(std::ranges::count_if(piecesOf(position, player), isAtHome));
}

std::optional<Reason> findDevelopment(const PlayedLine &line)
{
    const PlacedPiece moved = line.moved();
    if (!isAtHome({moved.piece, line.move().from}) || rankFor(line.player(), line.move().to) == 0
        || line.before().fullmoveNumber() > kDevelopingMoves)
        return std::nullopt;
    return Reason{.motif = Motif::Development, .player = line.player(), .pieces = {moved}};
}

std::optional<Reason> findRookPlace(const PlayedLine &line)
{
    const PlacedPiece rook = line.moved();
    if (rook.piece.type != PieceType::Rook || line.move().promotion || line.captured()
        || isLoose(line.after(), rook.square))
        return std::nullopt;
    const int rank = line.move().to.rank();
    if (rankFor(line.player(), rook.square) == 6 && rank != line.move().from.rank()) {
        const bool cutsOffKing = rankFor(line.player(), line.after().kingSquare(line.opponent())) == 7;
        const bool findsPawns = std::ranges::any_of(piecesOf(line.after(), line.opponent()), [&](const PlacedPiece &other) {
            return other.piece.type == PieceType::Pawn && other.square.rank() == rank;
        });
        if (cutsOffKing || findsPawns)
            return Reason{.motif = Motif::SeventhRank, .player = line.player(), .pieces = {rook}};
    }
    const int file = line.move().to.file();
    if (file == line.move().from.file() || isEndgame(line.after()))
        return std::nullopt;
    if (hasPawnOnFile(line.after(), line.player(), file))
        return std::nullopt;
    const bool half = hasPawnOnFile(line.after(), line.opponent(), file);
    return Reason{.motif = half ? Motif::HalfOpenFile : Motif::OpenFile, .player = line.player(), .pieces = {rook}};
}

std::optional<Reason> findConnectedRooks(const PlayedLine &line)
{
    std::vector<PlacedPiece> rooks = piecesOf(line.after(), line.player());
    std::erase_if(rooks, [&](const PlacedPiece &placed) {
        return placed.piece.type != PieceType::Rook || rankFor(line.player(), placed.square) != 0;
    });
    if (rooks.size() != 2 || isEndgame(line.after()) || !attacks(line.after(), rooks[0].square, rooks[1].square))
        return std::nullopt;
    const bool before = line.before().pieceAt(rooks[0].square) == rooks[0].piece
        && line.before().pieceAt(rooks[1].square) == rooks[1].piece
        && attacks(line.before(), rooks[0].square, rooks[1].square);
    if (before || line.moved().piece.type == PieceType::Rook)
        return std::nullopt;
    return Reason{.motif = Motif::ConnectedRooks, .player = line.player(), .pieces = rooks};
}

std::optional<Reason> findDoubledRooks(const PlayedLine &line)
{
    const PlacedPiece rook = line.moved();
    if (rook.piece.type != PieceType::Rook || line.captured() || line.move().promotion)
        return std::nullopt;
    for (const PlacedPiece &other : piecesOf(line.after(), line.player())) {
        const bool onFile = other.square.file() == rook.square.file() && line.move().from.file() != rook.square.file();
        if (other.piece == rook.piece && onFile && attacks(line.after(), rook.square, other.square))
            return Reason{.motif = Motif::DoubledRooks, .player = line.player(), .pieces = {rook, other}};
    }
    return std::nullopt;
}

std::optional<Reason> findRookBehindPassedPawn(const PlayedLine &line)
{
    const PlacedPiece rook = line.moved();
    if (rook.piece.type != PieceType::Rook || line.captured() || line.move().promotion || isLoose(line.after(), rook.square))
        return std::nullopt;
    for (const Color color : {line.player(), line.opponent()}) {
        const auto isBehind = [&](Square square, const PlacedPiece &pawn) {
            return square.file() == pawn.square.file() && rankFor(color, square) < rankFor(color, pawn.square);
        };
        for (const PlacedPiece &pawn : piecesOf(line.after(), color)) {
            if (isPassed(line.after(), pawn) && isBehind(rook.square, pawn) && !isBehind(line.move().from, pawn)
                && attacks(line.after(), rook.square, pawn.square))
                return Reason{.motif = Motif::RookBehindPassedPawn, .player = line.player(), .pieces = {rook, pawn}};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findStoppedPassedPawn(const PlayedLine &line)
{
    const PlacedPiece moved = line.moved();
    if (moved.piece.type == PieceType::Pawn || line.captured() || isLoose(line.after(), moved.square))
        return std::nullopt;
    const auto isInFront = [&](Square square, const PlacedPiece &pawn) {
        const int steps = rankFor(line.opponent(), square) - rankFor(line.opponent(), pawn.square);
        const bool isKing = moved.piece.type == PieceType::King && isEndgame(line.after());
        return square.file() == pawn.square.file() && (steps == 1 || (isKing && steps == 2));
    };
    for (const PlacedPiece &pawn : piecesOf(line.after(), line.opponent())) {
        if (isPassed(line.after(), pawn) && isInFront(moved.square, pawn) && !isInFront(line.move().from, pawn))
            return Reason{.motif = Motif::StopsPassedPawn, .player = line.player(), .pieces = {moved, pawn}};
    }
    return std::nullopt;
}

std::optional<Reason> findAimAtKing(const PlayedLine &line)
{
    const PlacedPiece moved = line.moved();
    const PlacedPiece king{{line.opponent(), PieceType::King}, line.after().kingSquare(line.opponent())};
    if (moved.piece.type == PieceType::Pawn || moved.piece.type == PieceType::King || line.captured() || line.after().inCheck()
        || isEndgame(line.after()) || isLoose(line.after(), moved.square))
        return std::nullopt;
    const std::vector<Square> around = attackedSquares(line.after(), king.square);
    const auto aimed = [&](const Position &position, Square from) {
        return std::ranges::count_if(around, [&](Square square) { return attacks(position, from, square); });
    };
    if (aimed(line.after(), moved.square) < 2 || aimed(line.before(), line.move().from) > 0)
        return std::nullopt;
    return Reason{.motif = Motif::AimsAtKing, .player = line.player(), .pieces = {moved, king}};
}

std::optional<Reason> findCentralKnight(const PlayedLine &line)
{
    const PlacedPiece moved = line.moved();
    const auto isMiddle = [](int value) { return value == 3 || value == 4; };
    const bool isCentral = isMiddle(moved.square.file()) && isMiddle(moved.square.rank());
    if (moved.piece.type != PieceType::Knight || !isCentral || line.captured() || isLoose(line.after(), moved.square)
        || (!line.continuation().empty() && line.continuation().front().to == moved.square))
        return std::nullopt;
    return Reason{.motif = Motif::CentralKnight, .player = line.player(), .pieces = {moved}};
}

} // namespace core
