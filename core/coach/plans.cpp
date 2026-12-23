// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/plans.h"

#include "core/coach/castling_rights.h"
#include "core/coach/endgame_king.h"
#include "core/coach/pawns.h"

#include <algorithm>
#include <cstdlib>

namespace core {

namespace {

constexpr std::size_t kNextMove = 1;
// Three moves of the player
constexpr std::size_t kPlannedPlies = 6;

// The next move of the player in the line, if it was also possible right after this move, whatever the reply.
std::optional<MoveInPosition> nextMove(const PlayedLine &line)
{
    if (line.continuation().size() <= kNextMove || !line.nextThreat())
        return std::nullopt;
    const Move &move = line.continuation()[kNextMove];
    if (!line.nextThreat()->after(move))
        return std::nullopt;
    return MoveInPosition{line.positions()[kNextMove], move};
}

bool canCastle(const Position &position, Color player)
{
    return std::ranges::any_of(position.legalMoves(), [&](const Move &move) {
        return move.from == position.kingSquare(player) && std::abs(move.to.file() - move.from.file()) == 2;
    });
}

} // namespace

std::optional<Reason> findPreparedCastling(const PlayedLine &line)
{
    if (!line.withoutMove() || !line.nextThreat() || !mayCastle(line.after(), line.player())
        || canCastle(line.before(), line.player()) || !canCastle(*line.nextThreat(), line.player()))
        return std::nullopt;
    return Reason{.motif = Motif::PreparesCastling, .player = line.player()};
}

std::optional<Reason> findSupportedAdvance(const PlayedLine &line)
{
    if (line.moved().piece.type == PieceType::King || line.captured() || line.move().promotion)
        return std::nullopt;
    const Square moved = line.move().to;
    for (std::size_t index = kNextMove; index < std::min(line.continuation().size(), kPlannedPlies); index += 2) {
        const Move &next = line.continuation()[index];
        // Another piece may stand on the square by now.
        if (next.from == moved || next.to == moved || line.continuation()[index - 1].to == moved)
            return std::nullopt;
        const Position &position = line.positions()[index];
        const bool isAdvance = position.pieceAt(next.from)->type == PieceType::Pawn && next.from.file() == next.to.file()
            && !next.promotion;
        const Position &advanced = line.positions()[index + 1];
        if (!isAdvance || !attacks(advanced, moved, next.to) || attackersOf(advanced, next.to, line.opponent()).empty())
            continue;
        const std::optional<Position> before = line.before().after(next);
        if (before && attacks(*before, line.move().from, next.to))
            return std::nullopt;
        return Reason{.motif = Motif::SupportsAdvance, .player = line.player(), .pieces = {line.moved()},
                      .move = MoveInPosition{position, next}};
    }
    return std::nullopt;
}

std::optional<Reason> findPreparation(const PlayedLine &line)
{
    const std::optional<MoveInPosition> next = nextMove(line);
    if (!next || line.before().inCheck() || line.captured() || next->move.from == line.move().to
        || next->move.from == line.after().kingSquare(line.player()) || line.before().after(next->move))
        return std::nullopt;
    return Reason{.motif = Motif::Preparation, .player = line.player(), .move = next};
}

std::optional<Reason> findRoute(const PlayedLine &line)
{
    const PieceType type = line.moved().piece.type;
    const Square from = line.move().from;
    if (line.before().inCheck() || line.captured() || line.move().promotion || type == PieceType::Pawn || !line.nextThreat()
        || (type == PieceType::King && !isEndgame(line.after())))
        return std::nullopt;
    for (std::size_t index = kNextMove; index < std::min(line.continuation().size(), kPlannedPlies); index += 2) {
        const Move &next = line.continuation()[index];
        if (next.from != line.move().to)
            continue;
        // A rook reaches every square with two moves. Only the last ranks are a target worth mentioning.
        // A king that only walks to and fro is on no way at all.
        const bool isTarget = type == PieceType::Rook ? rankFor(line.player(), next.to) >= 6
            : type != PieceType::King || rankFor(line.player(), next.to) > rankFor(line.player(), from);
        if (!isTarget || line.positions()[index].pieceAt(next.to) || next.to == from || attacks(line.before(), from, next.to)
            || !line.nextThreat()->after(next))
            return std::nullopt;
        return Reason{.motif = Motif::Route, .player = line.player(), .pieces = {line.moved()}, .square = next.to};
    }
    return std::nullopt;
}

std::optional<Reason> findPlan(const PlayedLine &line)
{
    if (line.continuation().size() <= kNextMove)
        return std::nullopt;
    return Reason{.motif = Motif::Plan, .player = line.player(),
                  .move = MoveInPosition{line.after(), line.continuation()[0]},
                  .followUp = MoveInPosition{line.positions()[kNextMove], line.continuation()[kNextMove]}};
}

} // namespace core
