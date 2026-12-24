// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/pawns.h"

#include "core/coach/endgame_king.h"
#include "core/coach/loose_piece.h"

#include <algorithm>
#include <cstdlib>

namespace core {

namespace {

constexpr int kOpeningMoves = 10;
constexpr int kFightForCenterMoves = 15;

bool isPawnMove(const PlayedLine &line)
{
    return line.before().pieceAt(line.move().from)->type == PieceType::Pawn;
}

bool isCentral(Square square)
{
    return square.file() >= 3 && square.file() <= 4 && square.rank() >= 3 && square.rank() <= 4;
}

// Bishops and queens that stand behind their own pawns
bool canMove(const Position &position, const PlacedPiece &placed)
{
    return std::ranges::any_of(attackedSquares(position, placed.square), [&](Square square) {
        const std::optional<Piece> piece = position.pieceAt(square);
        return !piece || piece->color != placed.piece.color;
    });
}

} // namespace

int rankFor(Color player, Square square)
{
    return player == Color::White ? square.rank() : 7 - square.rank();
}

bool isPassed(const Position &position, const PlacedPiece &piece)
{
    if (piece.piece.type != PieceType::Pawn)
        return false;
    const Color color = piece.piece.color;
    const Color opponent = color == Color::White ? Color::Black : Color::White;
    return std::ranges::none_of(piecesOf(position, opponent), [&](const PlacedPiece &other) {
        return other.piece.type == PieceType::Pawn && std::abs(other.square.file() - piece.square.file()) <= 1
            && rankFor(color, other.square) > rankFor(color, piece.square);
    });
}

std::optional<Reason> findPromotion(const PlayedLine &line)
{
    if (!line.move().promotion)
        return std::nullopt;
    return Reason{.motif = Motif::Promotion, .player = line.player(), .pieces = {line.moved()}};
}

std::optional<Reason> findOfferedPawn(const PlayedLine &line)
{
    const Square to = line.move().to;
    if (!isPawnMove(line) || line.captured() || line.move().promotion || !isLoose(line.after(), to))
        return std::nullopt;
    // A pawn that was lost anyway is no offer.
    if (line.withoutMove() && isLoose(*line.withoutMove(), line.move().from))
        return std::nullopt;
    const bool accepted = !line.continuation().empty() && line.continuation().front().to == to;
    return accepted ? std::optional(Reason{.motif = Motif::OfferedPawn, .player = line.player(), .pieces = {line.moved()}})
                    : std::nullopt;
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
    return Reason{.motif = Motif::AdvancedPassedPawn, .player = line.player(), .pieces = {pawn},
                  .number = 7 - rankFor(line.player(), pawn.square)};
}

std::optional<Reason> findCenterPawn(const PlayedLine &line)
{
    const Square to = line.move().to;
    if (!isPawnMove(line) || line.captured() || line.before().fullmoveNumber() > kOpeningMoves || !isCentral(to)
        || isLoose(line.after(), to))
        return std::nullopt;
    return Reason{.motif = Motif::CenterPawn, .player = line.player(), .pieces = {line.moved()}};
}

std::optional<Reason> findCenterControl(const PlayedLine &line)
{
    if (!isPawnMove(line) || line.captured() || line.before().fullmoveNumber() > kFightForCenterMoves
        || isLoose(line.after(), line.move().to))
        return std::nullopt;
    for (const Square square : attackedSquares(line.after(), line.move().to)) {
        if (isCentral(square)) {
            return Reason{.motif = Motif::CenterControl, .player = line.player(), .pieces = {line.moved()}, .square = square};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findPawnStorm(const PlayedLine &line)
{
    const Square to = line.move().to;
    const Square target = line.after().kingSquare(line.opponent());
    const auto isFar = [&](Square king) { return std::abs(to.file() - king.file()) > 2; };
    // A king in the middle may still castle to the other side.
    const bool hasCastled = target.file() < 3 || target.file() > 4;
    if (!isPawnMove(line) || line.captured() || line.move().promotion || rankFor(line.player(), to) < 3 || isFar(target)
        || !hasCastled || rankFor(line.opponent(), target) > 1 || !isFar(line.after().kingSquare(line.player()))
        || isEndgame(line.after()) || isLoose(line.after(), to))
        return std::nullopt;
    return Reason{.motif = Motif::PawnStorm, .player = line.player(),
                  .pieces = {line.moved(), {{line.opponent(), PieceType::King}, target}}};
}

std::optional<Reason> findOpenedLines(const PlayedLine &line)
{
    // After a promotion, the new piece did not stand on the board before.
    if (!isPawnMove(line) || line.move().promotion || line.before().fullmoveNumber() > kOpeningMoves
        || isLoose(line.after(), line.move().to))
        return std::nullopt;
    std::vector<PlacedPiece> pieces{line.moved()};
    for (const PlacedPiece &piece : piecesOf(line.after(), line.player())) {
        const bool looksFar = piece.piece.type == PieceType::Bishop || piece.piece.type == PieceType::Queen;
        if (looksFar && !canMove(line.before(), piece) && canMove(line.after(), piece))
            pieces.push_back(piece);
    }
    if (pieces.size() != 2 && pieces.size() != 3)
        return std::nullopt;
    return Reason{.motif = Motif::OpenedLines, .player = line.player(), .pieces = pieces};
}

std::optional<Reason> findPawnLever(const PlayedLine &line)
{
    if (!isPawnMove(line) || line.captured() || line.move().promotion || isLoose(line.after(), line.move().to))
        return std::nullopt;
    for (const Square square : attackedSquares(line.after(), line.move().to)) {
        const PlacedPiece pawn{{line.opponent(), PieceType::Pawn}, square};
        if (line.after().pieceAt(square) == pawn.piece)
            return Reason{.motif = Motif::PawnLever, .player = line.player(), .pieces = {line.moved(), pawn}};
    }
    return std::nullopt;
}

std::optional<Reason> findTakenSquare(const PlayedLine &line)
{
    if (!isPawnMove(line) || line.captured() || line.move().promotion || line.after().inCheck()
        || isLoose(line.after(), line.move().to))
        return std::nullopt;
    const std::vector<Square> attacked = attackedSquares(line.after(), line.move().to);
    for (const PieceType type : {PieceType::Knight, PieceType::Bishop}) {
        for (const Move &reply : line.after().legalMoves()) {
            // Bishops have many squares. Only those in the player's own half are annoying.
            const bool matters = type != PieceType::Bishop || rankFor(line.player(), reply.to) <= 3;
            if (line.after().pieceAt(reply.from)->type == type && matters && std::ranges::count(attacked, reply.to) > 0
                && !line.after().pieceAt(reply.to) && attackersOf(line.before(), reply.to, line.player()).empty()) {
                return Reason{.motif = Motif::TakenSquare, .player = line.player(),
                              .pieces = {line.moved(), {{line.opponent(), type}, reply.from}}, .square = reply.to};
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
    const bool inFront = rankFor(line.player(), line.move().from) == 1 && std::abs(file - king.file()) <= 1;
    if (!isPawnMove(line) || !atEdge || rankFor(line.player(), king) != 0 || !inFront)
        return std::nullopt;
    if (!line.withoutMove())
        return std::nullopt;
    const bool inDanger = std::ranges::any_of(line.withoutMove()->legalMoves(), [&](const Move &move) {
        const PieceType type = line.before().pieceAt(move.from)->type;
        return (type == PieceType::Rook || type == PieceType::Queen) && rankFor(line.player(), move.to) == 0
            && line.withoutMove()->after(move)->inCheck();
    });
    if (!inDanger)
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
