// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/activity.h"

#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace core {

namespace {

constexpr int kDevelopingMoves = 20;
constexpr int kEndgameMaterial = 8;
constexpr int kClearlyMoreSquares = 3;

bool isAtHome(const PlacedPiece &placed)
{
    if (rankFor(placed.piece.color, placed.square) != 0)
        return false;
    const int file = placed.square.file();
    return placed.piece.type == PieceType::Knight ? file == 1 || file == 6
                                                  : placed.piece.type == PieceType::Bishop && (file == 2 || file == 5);
}

// 0 for the four central squares, 3 at the edge
int distanceToCenter(Square square)
{
    const auto toMiddle = [](int value) { return value < 4 ? 3 - value : value - 4; };
    return std::max(toMiddle(square.file()), toMiddle(square.rank()));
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

int rankFor(Color player, Square square)
{
    return player == Color::White ? square.rank() : 7 - square.rank();
}

int reach(const Position &position, Square square)
{
    const Color color = position.pieceAt(square)->color;
    return static_cast<int>(std::ranges::count_if(attackedSquares(position, square), [&](Square target) {
        const std::optional<Piece> piece = position.pieceAt(target);
        return !piece || piece->color != color;
    }));
}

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

std::optional<Reason> findActiveKing(const PlayedLine &line)
{
    if (line.moved().piece.type != PieceType::King || !isEndgame(line.after()) || line.before().inCheck()
        || distanceToCenter(line.move().to) >= distanceToCenter(line.move().from))
        return std::nullopt;
    return Reason{.motif = Motif::ActiveKing, .player = line.player(), .pieces = {line.moved()}};
}

std::optional<Reason> findRookPlace(const PlayedLine &line)
{
    const PlacedPiece rook = line.moved();
    if (rook.piece.type != PieceType::Rook || line.move().promotion)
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
    if (hasPawnOnFile(line.after(), line.player(), file)) {
        for (const Square square : attackedSquares(line.after(), rook.square)) {
            const bool inFront = square.file() == file && rankFor(line.player(), square) > rankFor(line.player(), rook.square);
            if (inFront && line.after().pieceAt(square) == Piece{line.player(), PieceType::Pawn}) {
                return Reason{.motif = Motif::RookBehindPawn, .player = line.player(),
                              .pieces = {rook, {{line.player(), PieceType::Pawn}, square}}};
            }
        }
        return std::nullopt;
    }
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

std::optional<Reason> findMoreActivity(const PlayedLine &line)
{
    const PieceType type = line.moved().piece.type;
    if (type == PieceType::King || type == PieceType::Pawn || line.move().promotion)
        return std::nullopt;
    const int previous = reach(line.before(), line.move().from);
    const int now = reach(line.after(), line.move().to);
    if (now - previous < kClearlyMoreSquares)
        return std::nullopt;
    return Reason{.motif = Motif::MoreActivity, .player = line.player(), .pieces = {line.moved()}, .number = now,
                  .previousNumber = previous};
}

} // namespace core
