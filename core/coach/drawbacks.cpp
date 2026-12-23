// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/drawbacks.h"

#include "core/coach/activity.h"
#include "core/coach/castling_rights.h"
#include "core/coach/pawns.h"
#include "core/coach/threats.h"

#include <algorithm>
#include <cstdlib>

namespace core {

namespace {

constexpr int kOpeningMoves = 12;
constexpr int kManyAtHome = 2;

bool isCheck(const Position &position, const Move &move)
{
    const std::optional<Position> after = position.after(move);
    return after && after->inCheck();
}

} // namespace

std::optional<Reason> findWeakenedKing(const PlayedLine &line)
{
    const Square king = line.after().kingSquare(line.player());
    if (line.moved().piece.type != PieceType::Pawn || rankFor(line.player(), king) > 1
        || std::abs(line.move().from.file() - king.file()) > 2 || line.continuation().empty() || !line.withoutMove())
        return std::nullopt;
    const Move &reply = line.continuation().front();
    if (!isCheck(line.after(), reply) || isCheck(*line.withoutMove(), reply))
        return std::nullopt;
    return Reason{.motif = Motif::WeakenedKing, .player = line.player(),
                  .pieces = {{{line.player(), PieceType::King}, king}, line.moved()},
                  .move = MoveInPosition{line.after(), reply}};
}

std::optional<Reason> findLostCastling(const PlayedLine &line)
{
    if (line.isCastling() || line.before().inCheck() || !mayCastle(line.before(), line.player())
        || mayCastle(line.after(), line.player())
        || std::ranges::none_of(piecesOf(line.after(), line.opponent()),
                                [](const PlacedPiece &placed) { return placed.piece.type == PieceType::Queen; }))
        return std::nullopt;
    const Square king = line.after().kingSquare(line.player());
    return Reason{.motif = Motif::LostCastling, .player = line.player(),
                  .pieces = {{{line.player(), PieceType::King}, king}}};
}

std::optional<Reason> findLostTime(const PlayedLine &line, const PlayedLine &best)
{
    const PieceType type = line.moved().piece.type;
    if (type == PieceType::Pawn || type == PieceType::King || type == PieceType::Rook || line.captured()
        || line.before().fullmoveNumber() > kOpeningMoves || line.before().inCheck() || line.after().inCheck()
        || rankFor(line.player(), line.move().from) == 0 || findEscapedAttack(line))
        return std::nullopt;
    const int waiting = undevelopedPieces(line.after(), line.player());
    if (waiting < kManyAtHome || (!best.isCastling() && !findDevelopment(best)))
        return std::nullopt;
    return Reason{.motif = Motif::LostTime, .player = line.player(), .pieces = {line.moved()}, .number = waiting};
}

} // namespace core
