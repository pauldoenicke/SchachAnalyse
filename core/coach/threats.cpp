// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/threats.h"

#include "core/coach/loose_piece.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <functional>

namespace core {

namespace {

std::optional<Move> mateInOne(const Position &position)
{
    for (const Move &move : position.legalMoves()) {
        const Position after = *position.after(move);
        if (after.inCheck() && after.legalMoves().empty())
            return move;
    }
    return std::nullopt;
}

// Does the piece attack the target only because of the move: it moved itself, its line was opened, or the moved
// piece attacks the same target, if need be from behind?
bool isCausedByMove(const PlayedLine &line, Square attacker, const PlacedPiece &target)
{
    const Square moved = line.move().to;
    return attacker == moved || !attacks(line.before(), attacker, target.square)
        || attacks(line.after(), moved, target.square) || pieceBehind(line.after(), moved, attacker) == target;
}

// The opponent takes there in spite of the protection, and nobody takes back.
bool isLostAtOnce(const PlayedLine &line, Square square)
{
    const std::vector<Move> &moves = line.continuation();
    return !moves.empty() && moves[0].to == square && (moves.size() < 2 || moves[1].to != square);
}

} // namespace

std::optional<Reason> findAvertedMate(const PlayedLine &line)
{
    if (!line.withoutMove())
        return std::nullopt;
    const std::optional<Move> mate = mateInOne(*line.withoutMove());
    if (!mate || mateInOne(line.after()))
        return std::nullopt;
    return Reason{.motif = Motif::AvertedMate, .player = line.player(), .move = MoveInPosition{*line.withoutMove(), *mate}};
}

std::optional<Reason> findMateThreat(const PlayedLine &line)
{
    if (!line.nextThreat() || mateInOne(line.after()))
        return std::nullopt;
    const std::optional<Move> mate = mateInOne(*line.nextThreat());
    if (!mate)
        return std::nullopt;
    return Reason{.motif = Motif::MateThreat, .player = line.player(), .move = MoveInPosition{*line.nextThreat(), *mate}};
}

std::optional<Reason> findPin(const PlayedLine &line)
{
    const PlacedPiece attacker = line.moved();
    if (isLoose(line.after(), attacker.square))
        return std::nullopt;
    for (const PlacedPiece &pinned : piecesOf(line.after(), line.opponent())) {
        if (pinned.piece.type == PieceType::Pawn || pinned.piece.type == PieceType::King)
            continue;
        const std::optional<PlacedPiece> behind = pieceBehind(line.after(), attacker.square, pinned.square);
        if (!behind || behind->piece.color != line.opponent())
            continue;
        const bool toKing = behind->piece.type == PieceType::King;
        const int worth = pieceValue(behind->piece.type);
        if (!toKing && (worth <= pieceValue(pinned.piece.type) || worth <= pieceValue(attacker.piece.type)))
            continue;
        // A piece that can take its attacker or simply leaves is not really pinned.
        const bool moves = !line.continuation().empty() && line.continuation().front().from == pinned.square;
        if (attacks(line.after(), pinned.square, attacker.square) || (!toKing && moves))
            continue;
        return Reason{.motif = Motif::Pin, .player = line.player(), .pieces = {attacker, pinned, *behind}};
    }
    return std::nullopt;
}

std::optional<Reason> findThreat(const PlayedLine &line)
{
    if (!line.nextThreat())
        return std::nullopt;
    const Position &next = *line.nextThreat();
    const Square moved = line.move().to;
    struct Attack
    {
        PlacedPiece attacker;
        PlacedPiece target;
        Move capture;
    };
    std::vector<Attack> attacksFound;
    for (const Move &move : next.legalMoves()) {
        const std::optional<Piece> target = next.pieceAt(move.to);
        if (!target || !isCausedByMove(line, move.from, {*target, move.to}) || !winsPiece(next, move)
            || isLoose(line.before(), move.to) || isLoose(line.after(), move.from))
            continue;
        const Attack attack{{*next.pieceAt(move.from), move.from}, {*target, move.to}, move};
        const auto known = std::ranges::find(attacksFound, attack.target, &Attack::target);
        if (known == attacksFound.end())
            attacksFound.push_back(attack);
        else if (move.from == moved)
            *known = attack;
    }
    if (attacksFound.empty())
        return std::nullopt;
    std::ranges::stable_sort(attacksFound, std::greater{},
                             [](const Attack &attack) { return pieceValue(attack.target.piece.type); });
    const Attack &first = attacksFound.front();
    if (attacksFound.size() == 1 && first.attacker.square != moved) {
        return Reason{.motif = Motif::CaptureThreat, .player = line.player(), .pieces = {first.target},
                      .move = MoveInPosition{next, first.capture}};
    }
    if (attacksFound.size() == 1)
        return Reason{.motif = Motif::Threat, .player = line.player(), .pieces = {first.attacker, first.target}};
    const Attack &second = attacksFound[1];
    if (first.attacker == second.attacker && first.attacker.square == moved) {
        return Reason{.motif = Motif::DoubleThreat, .player = line.player(),
                      .pieces = {first.attacker, first.target, second.target}};
    }
    return Reason{.motif = Motif::SeveralThreats, .player = line.player(), .pieces = {first.target, second.target}};
}

std::optional<Reason> findInterference(const PlayedLine &line)
{
    if (!line.nextThreat())
        return std::nullopt;
    for (const PlacedPiece &defender : attackersOf(line.after(), line.move().to, line.opponent())) {
        const std::optional<PlacedPiece> cutOff = pieceBehind(line.after(), defender.square, line.move().to);
        if (cutOff && cutOff->piece.color == line.opponent() && cutOff->piece.type != PieceType::King
            && attacks(line.before(), defender.square, cutOff->square) && !isLoose(line.before(), cutOff->square)
            && isLoose(*line.nextThreat(), cutOff->square) && !isLoose(line.after(), line.move().to)) {
            return Reason{.motif = Motif::Interference, .player = line.player(), .pieces = {line.moved(), defender, *cutOff}};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findPressure(const PlayedLine &line)
{
    if (isLoose(line.after(), line.move().to))
        return std::nullopt;
    std::optional<PlacedPiece> best;
    for (const PlacedPiece &target : piecesOf(line.after(), line.opponent())) {
        if (target.piece.type != PieceType::King && attacks(line.after(), line.move().to, target.square)
            && !attacks(line.before(), line.move().from, target.square)
            && (!best || pieceValue(target.piece.type) > pieceValue(best->piece.type)))
            best = target;
    }
    if (!best)
        return std::nullopt;
    return Reason{.motif = Motif::Pressure, .player = line.player(), .pieces = {line.moved(), *best}};
}

std::optional<Reason> findEscapedAttack(const PlayedLine &line)
{
    const Square from = line.move().from;
    const PieceType type = line.before().pieceAt(from)->type;
    if (!line.withoutMove() || type == PieceType::Pawn || type == PieceType::King || line.captured()
        || !isLoose(*line.withoutMove(), from) || isLoose(line.after(), line.move().to) || line.isTakenSoon())
        return std::nullopt;
    return Reason{.motif = Motif::EscapedAttack, .player = line.player(), .pieces = {line.moved()}, .square = from};
}

std::optional<Reason> findSupport(const PlayedLine &line)
{
    for (const PlacedPiece &piece : piecesOf(line.after(), line.player())) {
        if (piece.square != line.move().to && piece.piece.type != PieceType::King
            && attacks(line.after(), line.move().to, piece.square)
            && !attacks(line.before(), line.move().from, piece.square)
            && !attackersOf(line.after(), piece.square, line.opponent()).empty() && !isLoose(line.after(), piece.square))
            return Reason{.motif = Motif::Support, .player = line.player(), .pieces = {line.moved(), piece}};
    }
    return std::nullopt;
}

std::optional<Reason> findBlockedAttack(const PlayedLine &line)
{
    if (!line.withoutMove())
        return std::nullopt;
    for (const PlacedPiece &attacker : attackersOf(line.after(), line.move().to, line.opponent())) {
        const std::optional<PlacedPiece> target = pieceBehind(line.after(), attacker.square, line.move().to);
        if (target && target->piece.color == line.player() && attacks(line.before(), attacker.square, target->square)
            && isLoose(*line.withoutMove(), target->square) && !isLoose(line.after(), target->square)
            && !isLoose(line.after(), line.move().to)) {
            return Reason{.motif = Motif::BlockedAttack, .player = line.player(), .pieces = {line.moved(), attacker, *target}};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findProtection(const PlayedLine &line)
{
    if (!line.withoutMove())
        return std::nullopt;
    for (const PlacedPiece &piece : piecesOf(line.after(), line.player())) {
        if (piece.square != line.move().to && !isLostAtOnce(line, piece.square) && attacks(line.after(), line.move().to, piece.square)
            && !attacks(line.before(), line.move().from, piece.square) && isLoose(*line.withoutMove(), piece.square)
            && !isLoose(line.after(), piece.square) && !attackersOf(line.after(), piece.square, line.opponent()).empty())
            return Reason{.motif = Motif::Protection, .player = line.player(), .pieces = {line.moved(), piece}};
    }
    return std::nullopt;
}

} // namespace core
