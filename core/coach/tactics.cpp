// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/tactics.h"

#include "core/coach/loose_piece.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>

namespace core {

namespace {

// Does the attacker take the target, and does that pay off?
bool takes(const PlayedLine &line, const PlacedPiece &attacker, const PlacedPiece &target)
{
    const std::optional<std::size_t> position = line.whenCaptured(attacker.square, target.square);
    return position && line.gainsFrom(*position);
}

// The position after the next move of the player
constexpr std::size_t kNextMove = 2;

bool isKing(const PlacedPiece &placed)
{
    return placed.piece.type == PieceType::King;
}

int worthOf(const PlacedPiece &placed)
{
    return isKing(placed) ? 100 : pieceValue(placed.piece.type);
}

// If the first capture already wins something, the second piece must be worth more to be the point of the move.
bool isThePoint(const PlayedLine &line, PieceType target)
{
    return exchangeGain(line.before(), line.move()) <= 0
        || pieceValue(target) > pieceValue(line.captured()->piece.type);
}

} // namespace

std::optional<Reason> findFork(const PlayedLine &line)
{
    const PlacedPiece attacker = line.moved();
    std::vector<PlacedPiece> targets;
    for (const PlacedPiece &target : piecesOf(line.after(), line.opponent())) {
        const bool worthwhile = worthOf(target) > worthOf(attacker)
            || attackersOf(line.after(), target.square, line.opponent()).empty();
        if (worthwhile && attacks(line.after(), attacker.square, target.square))
            targets.push_back(target);
    }
    std::ranges::stable_sort(targets, std::greater{}, worthOf);
    const auto lost = std::ranges::find_if(
        targets, [&](const PlacedPiece &target) { return takes(line, attacker, target); });
    if (targets.size() < 2 || lost == targets.end())
        return std::nullopt;
    const PlacedPiece other = lost == targets.begin() ? targets[1] : targets[0];
    // Two pawns are just two pawns.
    if (other.piece.type == PieceType::Pawn)
        return std::nullopt;
    return Reason{.motif = Motif::Fork, .player = line.player(), .pieces = {attacker, *lost, other}, .material = line.gain()};
}

std::optional<Reason> findDiscoveredAttack(const PlayedLine &line)
{
    if (line.isCastling())
        return std::nullopt;
    for (const PlacedPiece &attacker : piecesOf(line.after(), line.player())) {
        if (attacker.square == line.move().to)
            continue;
        for (const PlacedPiece &target : piecesOf(line.after(), line.opponent())) {
            if (!isKing(target) && target.piece.type != PieceType::Pawn && attacks(line.after(), attacker.square, target.square)
                && !attacks(line.before(), attacker.square, target.square)
                && takes(line, attacker, target)) {
                return Reason{.motif = Motif::DiscoveredAttack, .player = line.player(),
                              .pieces = {line.moved(), attacker, target}, .material = line.gain()};
            }
        }
    }
    return std::nullopt;
}

std::optional<Reason> findSkewer(const PlayedLine &line)
{
    if (!line.gainsFrom(kNextMove) || line.continuation().size() < 2)
        return std::nullopt;
    const PlacedPiece attacker = line.moved();
    const Move &reply = line.continuation()[0];
    const Move &capture = line.continuation()[1];
    const std::optional<Piece> front = line.after().pieceAt(reply.from);
    const std::optional<PlacedPiece> behind = pieceBehind(line.after(), attacker.square, reply.from);
    if (!behind || behind->piece.color != line.opponent() || behind->piece.type == PieceType::Pawn
        || worthOf({*front, reply.from}) <= worthOf(*behind) || capture != Move{attacker.square, behind->square})
        return std::nullopt;
    return Reason{.motif = Motif::Skewer, .player = line.player(),
                  .pieces = {attacker, {*front, reply.from}, *behind}, .material = line.gain()};
}

std::optional<Reason> findRemovedDefender(const PlayedLine &line)
{
    if (!line.captured() || line.continuation().size() < 2
        || !line.gainsFrom(kNextMove))
        return std::nullopt;
    const PlacedPiece defender = *line.captured();
    const Move &capture = line.continuation()[1];
    const std::optional<Piece> target = line.after().pieceAt(capture.to);
    if (!target || target->color != line.opponent() || line.continuation()[0].from == capture.to
        || capture.to == line.move().to || line.continuation()[0].to == capture.to
        || !attacks(line.before(), defender.square, capture.to) || isLoose(line.before(), capture.to)
        || !isThePoint(line, target->type))
        return std::nullopt;
    return Reason{.motif = Motif::RemovedDefender, .player = line.player(),
                  .pieces = {defender, {*target, capture.to}}, .material = line.gain()};
}

std::optional<Reason> findOverloadedDefender(const PlayedLine &line)
{
    if (!line.captured() || !line.gainsFrom(kNextMove) || line.continuation().size() < 2)
        return std::nullopt;
    const Move &reply = line.continuation()[0];
    const Move &capture = line.continuation()[1];
    const std::optional<Piece> target = line.after().pieceAt(capture.to);
    if (reply.to != line.move().to || !target || target->color != line.opponent() || reply.from == capture.to
        || capture.to == reply.to || !attacks(line.after(), reply.from, capture.to)
        || attacks(line.positions()[1], reply.to, capture.to) || isLoose(line.before(), capture.to)
        || !isThePoint(line, target->type))
        return std::nullopt;
    const PlacedPiece defender{*line.after().pieceAt(reply.from), reply.from};
    return Reason{.motif = Motif::OverloadedDefender, .player = line.player(),
                  .pieces = {defender, *line.captured(), {*target, capture.to}}, .material = line.gain()};
}

std::optional<Reason> findCapturedLoosePiece(const PlayedLine &line)
{
    if (!line.captured() || line.isRecapture() || line.gain().pawns == 0
        || !attackersOf(line.after(), line.move().to, line.opponent()).empty())
        return std::nullopt;
    return Reason{.motif = Motif::CapturedLoosePiece, .player = line.player(), .pieces = {line.moved(), *line.captured()},
                  .material = line.gainByCapture()};
}

} // namespace core
