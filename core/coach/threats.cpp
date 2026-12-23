// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/threats.h"

#include "core/coach/endgame_king.h"
#include "core/coach/king_play.h"
#include "core/coach/loose_piece.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <functional>

namespace core {

namespace {

// Does the piece attack the target only because of the move: it moved itself, its line was opened, or the moved
// piece attacks the same target, if need be from behind?
bool isCausedByMove(const PlayedLine &line, Square attacker, const PlacedPiece &target)
{
    const Square moved = line.move().to;
    return attacker == moved || !attacks(line.before(), attacker, target.square)
        || attacks(line.after(), moved, target.square) || pieceBehind(line.after(), moved, attacker) == target;
}

// It is a fact that the moved piece attacks another one, even if the opponent could then take something else. Whoever
// threatens with other pieces must really win something.
bool isThreatened(const Position &position, const Move &capture, Square moved)
{
    return capture.from == moved ? exchangeGain(position, capture) > 0 : winsPiece(position, capture);
}

// The opponent takes there in spite of the protection, and nobody takes back.
bool isLostAtOnce(const PlayedLine &line, Square square)
{
    const std::vector<Move> &moves = line.continuation();
    return !moves.empty() && moves[0].to == square && (moves.size() < 2 || moves[1].to != square);
}

// The king or a piece worth more than the pinned one and the attacker
bool isWorthPinningTo(const PlacedPiece &behind, const PlacedPiece &pinned, const PlacedPiece &attacker)
{
    const int worth = pieceValue(behind.piece.type);
    return behind.piece.color == pinned.piece.color
        && (behind.piece.type == PieceType::King
            || (worth > pieceValue(pinned.piece.type) && worth > pieceValue(attacker.piece.type)));
}

bool isPinnedBy(const Position &position, const PlacedPiece &attacker, const PlacedPiece &piece)
{
    const std::optional<PlacedPiece> behind = pieceBehind(position, attacker.square, piece.square);
    const bool isPawn = piece.piece.type == PieceType::Pawn;
    return behind && isWorthPinningTo(*behind, piece, attacker) && (!isPawn || behind->piece.type == PieceType::King);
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
        if (!behind || !isWorthPinningTo(*behind, pinned, attacker))
            continue;
        const bool toKing = behind->piece.type == PieceType::King;
        // A piece that can take its attacker or simply leaves is not really pinned.
        const bool moves = !line.continuation().empty() && line.continuation().front().from == pinned.square;
        if (attacks(line.after(), pinned.square, attacker.square) || (!toKing && moves))
            continue;
        return Reason{.motif = Motif::Pin, .player = line.player(), .pieces = {attacker, pinned, *behind}};
    }
    return std::nullopt;
}

std::optional<Reason> findAttackOnPinnedPiece(const PlayedLine &line)
{
    const PlacedPiece moved = line.moved();
    if (isLoose(line.after(), moved.square))
        return std::nullopt;
    for (const PlacedPiece &target : piecesOf(line.after(), line.opponent())) {
        if (target.piece.type == PieceType::Pawn || target.piece.type == PieceType::King
            || !attacks(line.after(), moved.square, target.square) || attacks(line.before(), line.move().from, target.square))
            continue;
        for (const PlacedPiece &other : piecesOf(line.after(), line.player())) {
            if (other.square != moved.square && isPinnedBy(line.after(), other, target)
                && !attacks(line.after(), target.square, other.square))
                return Reason{.motif = Motif::AttacksPinnedPiece, .player = line.player(), .pieces = {moved, target}};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findReleasedPin(const PlayedLine &line)
{
    if (line.captured() || line.before().inCheck() || isEndgame(line.after()))
        return std::nullopt;
    for (const PlacedPiece &attacker : piecesOf(line.after(), line.opponent())) {
        for (const PlacedPiece &piece : piecesOf(line.after(), line.player())) {
            if (piece.square != line.move().to
                && !attacks(line.before(), piece.square, attacker.square)
                && isPinnedBy(line.before(), attacker, piece) && !isPinnedBy(line.after(), attacker, piece))
                return Reason{.motif = Motif::ReleasedPin, .player = line.player(), .pieces = {piece}};
        }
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
        if (!target || !isCausedByMove(line, move.from, {*target, move.to}) || !isThreatened(next, move, moved)
            || isLoose(line.before(), move.to))
            continue;
        // A pawn attacks a piece even if it can be taken: that is often the idea.
        const bool isPawnAttack = next.pieceAt(move.from)->type == PieceType::Pawn && target->type != PieceType::Pawn;
        if (!isPawnAttack && isLoose(line.after(), move.from))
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

std::optional<Reason> findEscapedAttack(const PlayedLine &line)
{
    const Square from = line.move().from;
    const PieceType type = line.before().pieceAt(from)->type;
    if (!line.withoutMove() || type == PieceType::Pawn || type == PieceType::King || line.captured()
        || !isLoose(*line.withoutMove(), from) || isLoose(line.after(), line.move().to) || isLostAtOnce(line, line.move().to))
        return std::nullopt;
    // A piece that could simply take its attacker has no need to run.
    if (std::ranges::any_of(line.before().legalMoves(), [&](const Move &move) {
            return move.from == from && attacks(line.before(), move.to, from) && winsPiece(line.before(), move);
        }))
        return std::nullopt;
    return Reason{.motif = Motif::EscapedAttack, .player = line.player(), .pieces = {line.moved()}};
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

std::optional<Reason> findCoveredPiece(const PlayedLine &line)
{
    if (line.captured() || line.before().inCheck() || line.move().promotion
        || (line.moved().piece.type == PieceType::King && !isEndgame(line.after())))
        return std::nullopt;
    std::optional<PlacedPiece> best;
    for (const PlacedPiece &piece : piecesOf(line.after(), line.player())) {
        // Heavy pieces need no cover against anything but other heavy pieces.
        const bool isNew = pieceValue(piece.piece.type) <= pieceValue(PieceType::Bishop) && piece.piece.type != PieceType::King
            && attacks(line.after(), line.move().to, piece.square)
            && attackersOf(line.before(), piece.square, line.player()).empty();
        if (isNew && (!best || pieceValue(piece.piece.type) > pieceValue(best->piece.type)))
            best = piece;
    }
    if (!best)
        return std::nullopt;
    return Reason{.motif = Motif::CoversPiece, .player = line.player(), .pieces = {line.moved(), *best}};
}

} // namespace core
