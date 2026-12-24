// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/king_play.h"

#include "core/coach/castling_rights.h"

#include <algorithm>

namespace core {

namespace {

PlacedPiece kingOf(const Position &position, Color color)
{
    return {{color, PieceType::King}, position.kingSquare(color)};
}

int homeRank(Color color)
{
    return color == Color::White ? 0 : 7;
}

// The king stands on his first rank, and his own pieces take every square in front of him.
bool isBackRankMate(const Position &position, const PlacedPiece &attacker, const PlacedPiece &king)
{
    const int rank = king.square.rank();
    if (rank != homeRank(king.piece.color) || attacker.square.rank() != rank
        || (attacker.piece.type != PieceType::Rook && attacker.piece.type != PieceType::Queen))
        return false;
    const int inFront = rank == 0 ? 1 : 6;
    for (int file = std::max(0, king.square.file() - 1); file <= std::min(7, king.square.file() + 1); ++file) {
        const std::optional<Piece> piece = position.pieceAt(Square::at(file, inFront));
        if (!piece || piece->color != king.piece.color)
            return false;
    }
    return true;
}

} // namespace

std::optional<Move> mateInOne(const Position &position)
{
    for (const Move &move : position.legalMoves()) {
        const Position after = *position.after(move);
        if (after.inCheck() && after.legalMoves().empty())
            return move;
    }
    return std::nullopt;
}

std::optional<Reason> findMate(const PlayedLine &line)
{
    if (line.after().ending() != Ending::Checkmate)
        return std::nullopt;
    const PlacedPiece king = kingOf(line.after(), line.opponent());
    const std::vector<PlacedPiece> attackers = attackersOf(line.after(), king.square, line.player());
    const bool backRank = attackers.size() == 1 && isBackRankMate(line.after(), attackers.front(), king);
    return Reason{.motif = backRank ? Motif::BackRankMate : Motif::Checkmate, .player = line.player(),
                  .pieces = {attackers.front(), king}};
}

std::optional<Reason> findCheck(const PlayedLine &line)
{
    if (!line.after().inCheck())
        return std::nullopt;
    const PlacedPiece king = kingOf(line.after(), line.opponent());
    const std::vector<PlacedPiece> attackers = attackersOf(line.after(), king.square, line.player());
    if (attackers.size() > 1)
        return Reason{.motif = Motif::DoubleCheck, .player = line.player(), .pieces = {attackers[0], attackers[1], king}};
    if (attackers.front().square != line.move().to && !line.isCastling()) {
        return Reason{.motif = Motif::DiscoveredCheck, .player = line.player(),
                      .pieces = {line.moved(), attackers.front(), king}};
    }
    return Reason{.motif = Motif::Check, .player = line.player(), .pieces = {attackers.front(), king}};
}

std::optional<Reason> findCheckAnswer(const PlayedLine &line)
{
    if (!line.before().inCheck())
        return std::nullopt;
    const std::vector<PlacedPiece> attackers =
        attackersOf(line.before(), line.before().kingSquare(line.player()), line.opponent());
    if (line.captured() && *line.captured() == attackers.front() && attackers.size() == 1) {
        return Reason{.motif = Motif::CheckCapturesAttacker, .player = line.player(),
                      .pieces = {line.capturer(), attackers.front()}};
    }
    if (line.moved().piece.type == PieceType::King)
        return Reason{.motif = Motif::CheckEvaded, .player = line.player(), .pieces = {line.moved()}};
    return Reason{.motif = Motif::CheckBlocked, .player = line.player(), .pieces = {line.moved(), attackers.front()}};
}

std::optional<Reason> findCastling(const PlayedLine &line)
{
    if (!line.isCastling())
        return std::nullopt;
    const bool kingside = line.move().to.file() == 6;
    const Square rook = Square::at(kingside ? 5 : 3, line.move().to.rank());
    return Reason{.motif = kingside ? Motif::KingsideCastling : Motif::QueensideCastling, .player = line.player(),
                  .pieces = {line.moved(), {{line.player(), PieceType::Rook}, rook}}};
}

std::optional<Reason> findKingLosesCastling(const PlayedLine &line)
{
    if (!line.after().inCheck() || !mayCastle(line.after(), line.opponent()))
        return std::nullopt;
    const std::vector<Move> replies = line.after().legalMoves();
    const PlacedPiece king = kingOf(line.after(), line.opponent());
    if (replies.empty() || std::ranges::any_of(replies, [&](const Move &reply) { return reply.from != king.square; }))
        return std::nullopt;
    return Reason{.motif = Motif::KingLosesCastling, .player = line.player(), .pieces = {king}};
}

} // namespace core
