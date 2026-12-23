// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/consequences.h"

#include "core/coach/activity.h"
#include "core/coach/castling_rights.h"
#include "core/coach/endgame_king.h"
#include "core/coach/king_play.h"
#include "core/coach/loose_piece.h"
#include "core/coach/pawns.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

namespace core {

namespace {

// Indices of positions in the line. Four moves of each side, further on a human does not see the connection.
constexpr std::size_t kHorizon = 7;
constexpr int kOpeningMoves = 14;
constexpr int kManyChecks = 3;

// One side of the line: its moves lead to every second position.
class Side
{
public:
    Side(const PlayedLine &line, Color color) : line_(line), color_(color) { }

    Color color() const { return color_; }
    Color other() const { return color_ == Color::White ? Color::Black : Color::White; }
    std::size_t end() const { return std::min(line_.positions().size(), kHorizon + 1); }
    const Position &position(std::size_t index) const { return line_.positions()[index]; }
    const Position &before(std::size_t index) const { return index == 0 ? line_.before() : line_.positions()[index - 1]; }
    const Move &move(std::size_t index) const { return index == 0 ? line_.move() : line_.continuation()[index - 1]; }
    MoveInPosition moveInPosition(std::size_t index) const { return {before(index), move(index)}; }
    // The first of the two sides' own positions
    std::size_t first() const { return color_ == line_.player() ? 0 : 1; }

private:
    const PlayedLine &line_;
    Color color_;
};

std::optional<Reason> findLaterGain(const PlayedLine &line, const Side &side)
{
    const GainAlongLine found = lastingGain(line.positions(), line.earlier(), side.color(), kHorizon);
    if (found.gain.worth == 0 || found.position > kHorizon)
        return std::nullopt;
    // The greatest capture of this side up to there. Taking back only counts if there is nothing else.
    std::optional<std::size_t> decisive;
    int most = 0;
    for (std::size_t index = side.first(); index <= found.position; index += 2) {
        const int won = materialBalance(side.position(index), side.color()) - materialBalance(side.before(index), side.color());
        const bool sameSquare = index > 0 && side.move(index - 1).to == side.move(index).to;
        const int lost = !sameSquare ? 0
            : materialBalance(side.before(index - 1), side.color()) - materialBalance(side.before(index), side.color());
        if (won > 0 && (!decisive || won - lost > most)) {
            decisive = index;
            most = won - lost;
        }
    }
    if (!decisive)
        return std::nullopt;
    // After an even trade of a knight for a bishop, either of them could be named as won. The captured one is clearer.
    MaterialGain gain = found.gain;
    const std::optional<Piece> captured = side.before(*decisive).pieceAt(side.move(*decisive).to);
    if (captured && ((captured->type == PieceType::Bishop && gain.knights > 0 && gain.bishops == 0)
                     || (captured->type == PieceType::Knight && gain.bishops > 0 && gain.knights == 0)))
        std::swap(gain.knights, gain.bishops);
    return Reason{.motif = Motif::LaterGain, .player = side.color(), .move = side.moveInPosition(*decisive), .material = gain};
}

// The side threatens mate with its second or third move.
std::optional<Reason> findLaterMateThreat(const Side &side)
{
    for (std::size_t index = side.first() + 2; index < std::min(side.end(), side.first() + 5); index += 2) {
        const std::optional<Position> next = withTurnPassed(side.position(index));
        const std::optional<Move> mate = next ? mateInOne(*next) : std::nullopt;
        if (mate) {
            return Reason{.motif = Motif::LaterMateThreat, .player = side.color(), .move = side.moveInPosition(index),
                          .followUp = MoveInPosition{*next, *mate}};
        }
    }
    return std::nullopt;
}

// The side attacks a piece with its second move.
std::optional<Reason> findLaterThreat(const Side &side)
{
    const std::size_t index = side.first() + 2;
    if (index + 1 >= side.end())
        return std::nullopt;
    const Move &move = side.move(index);
    const Position &position = side.position(index);
    const std::optional<Position> next = withTurnPassed(position);
    const Square moved = move.to;
    if (!next || position.pieceAt(moved)->type == PieceType::King || isLoose(position, moved))
        return std::nullopt;
    std::optional<PlacedPiece> target;
    for (const PlacedPiece &piece : piecesOf(position, side.other())) {
        const bool counts = piece.piece.type != PieceType::Pawn && piece.piece.type != PieceType::King
            && (!target || pieceValue(piece.piece.type) > pieceValue(target->piece.type));
        if (counts && attacks(position, moved, piece.square) && !isLoose(side.before(index), piece.square)
            && next->after({moved, piece.square}) && exchangeGain(*next, {moved, piece.square}) > 0)
            target = piece;
    }
    if (!target)
        return std::nullopt;
    return Reason{.motif = Motif::LaterThreat, .player = side.color(), .pieces = {{*position.pieceAt(moved), moved}, *target},
                  .move = side.moveInPosition(index)};
}

std::optional<Reason> findKingHunt(const Side &side)
{
    std::optional<std::size_t> first;
    int checks = 0;
    int escapes = 0;
    for (std::size_t index = side.first(); index < side.end(); index += 2) {
        if (!side.position(index).inCheck())
            continue;
        first = first.value_or(index);
        if (index + 1 < side.end()) {
            const Move &answer = side.move(index + 1);
            const bool kingMoves = answer.from == side.position(index).kingSquare(side.other());
            // A check that only trades pieces drives nobody around.
            if (!kingMoves && answer.to == side.move(index).to)
                continue;
            escapes += kingMoves;
        }
        ++checks;
    }
    // It has to begin with the first or second move, otherwise nobody sees the connection.
    if (checks < kManyChecks || escapes < kManyChecks - 1 || *first > side.first() + 2)
        return std::nullopt;
    const Position &position = side.position(*first);
    return Reason{.motif = Motif::KingHunt, .player = side.color(),
                  .pieces = {{{side.other(), PieceType::King}, position.kingSquare(side.other())}},
                  .move = side.moveInPosition(*first), .number = checks};
}

std::optional<Reason> findLaterCastlingLoss(const PlayedLine &line, const Side &side)
{
    const std::vector<PlacedPiece> attackers = piecesOf(side.position(side.end() - 1), side.color());
    const bool isDangerous = std::ranges::any_of(attackers, [](const PlacedPiece &placed) {
        return placed.piece.type == PieceType::Queen;
    });
    if (!isDangerous || !mayCastle(line.before(), side.other()))
        return std::nullopt;
    for (std::size_t index = side.first(); index + 1 < side.end(); index += 2) {
        const Move &answer = side.move(index + 1);
        if (answer.from != side.position(index).kingSquare(side.other()))
            continue;
        if (!side.position(index).inCheck() || !mayCastle(side.position(index), side.other()))
            return std::nullopt;
        return Reason{.motif = Motif::LaterCastlingLoss, .player = side.color(),
                      .pieces = {{{side.other(), PieceType::King}, answer.to}}, .move = side.moveInPosition(index)};
    }
    return std::nullopt;
}

std::optional<Reason> findLaterPassedPawn(const PlayedLine &line, const Side &side)
{
    const std::size_t last = side.end() - 1;
    for (const PlacedPiece &pawn : piecesOf(side.position(last), side.color())) {
        if (!isPassed(side.position(last), pawn) || rankFor(side.color(), pawn.square) < 3
            || isLoose(side.position(last), pawn.square))
            continue;
        // Follows the pawn back to where it came from.
        Square square = pawn.square;
        std::optional<std::size_t> since;
        Square passedOn = square;
        for (std::size_t index = last;; --index) {
            if (!isPassed(side.position(index), {pawn.piece, square}))
                break;
            since = index;
            passedOn = square;
            if (side.move(index).to == square)
                square = side.move(index).from;
            if (index == 0) {
                if (isPassed(line.before(), {pawn.piece, square}))
                    since.reset();
                break;
            }
        }
        if (since)
            return Reason{.motif = Motif::LaterPassedPawn, .player = side.color(), .pieces = {{pawn.piece, passedOn}},
                          .move = side.moveInPosition(*since)};
    }
    return std::nullopt;
}

bool hasPieces(const Position &position)
{
    return std::ranges::any_of(std::array{Color::White, Color::Black}, [&](Color color) {
        return std::ranges::any_of(piecesOf(position, color), [](const PlacedPiece &placed) {
            return placed.piece.type != PieceType::Pawn && placed.piece.type != PieceType::King;
        });
    });
}

std::optional<Reason> findLaterPawnEndgame(const PlayedLine &line, const Side &side)
{
    if (!hasPieces(line.before()))
        return std::nullopt;
    for (std::size_t index = 0; index < side.end(); ++index) {
        const Position &position = side.position(index);
        const std::vector<PlacedPiece> own = piecesOf(position, side.color());
        // Without a pawn, or if the game is over, there is nothing to win any more.
        if (!hasPieces(position) && own.size() > 1 && !position.legalMoves().empty())
            return Reason{.motif = Motif::LaterPawnEndgame, .player = side.color(), .move = side.moveInPosition(index)};
    }
    return std::nullopt;
}

std::optional<Reason> findInvadingKing(const PlayedLine &line, const Side &side)
{
    const Position &last = side.position(side.end() - 1);
    const Square king = last.kingSquare(side.color());
    const int steps = rankFor(side.color(), king) - rankFor(side.color(), line.before().kingSquare(side.color()));
    if (!isEndgame(last) || last.inCheck() || rankFor(side.color(), king) < 4 || steps < 1)
        return std::nullopt;
    return Reason{.motif = Motif::KingInvades, .player = side.color(), .pieces = {{{side.color(), PieceType::King}, king}}};
}

std::optional<Reason> findGainedTime(const Side &side)
{
    std::vector<PlacedPiece> attackers;
    std::optional<std::size_t> first;
    for (std::size_t index = side.first(); index + 1 < side.end(); index += 2) {
        const Move &move = side.move(index);
        const Move &answer = side.move(index + 1);
        const std::optional<Position> next = withTurnPassed(side.position(index));
        if (side.before(index).pieceAt(move.to) || !next || !attacks(side.position(index), move.to, answer.from)
            || !isLoose(*next, answer.from) || isLoose(side.before(index), answer.from) || side.position(index).pieceAt(answer.to))
            continue;
        attackers.push_back({*side.position(index).pieceAt(move.to), move.to});
        first = first.value_or(index);
    }
    if (attackers.size() < 2)
        return std::nullopt;
    return Reason{.motif = Motif::GainedTime, .player = side.color(), .pieces = {attackers[0], attackers[1]},
                  .move = side.moveInPosition(*first), .number = static_cast<int>(attackers.size())};
}

std::optional<Reason> findMoreDevelopment(const PlayedLine &line, const Side &side)
{
    const Position &last = side.position(side.end() - 1);
    const int waiting = undevelopedPieces(last, side.other());
    const int own = undevelopedPieces(last, side.color());
    if (line.before().fullmoveNumber() > kOpeningMoves || side.end() <= kHorizon || waiting < 2 || waiting - own < 2)
        return std::nullopt;
    return Reason{.motif = Motif::MoreDevelopment, .player = side.color(), .number = waiting};
}

std::vector<PlacedPiece> pawnsOnFile(const Position &position, Color color, int file)
{
    std::vector<PlacedPiece> pawns = piecesOf(position, color);
    std::erase_if(pawns, [&](const PlacedPiece &placed) {
        return placed.piece.type != PieceType::Pawn || placed.square.file() != file;
    });
    return pawns;
}

} // namespace

std::vector<Reason> consequencesOf(const PlayedLine &line, Color color)
{
    const Side side(line, color);
    std::vector<Reason> reasons;
    for (const std::optional<Reason> &found :
         {findLaterGain(line, side), findKingHunt(side), findLaterMateThreat(side), findLaterThreat(side),
          findLaterCastlingLoss(line, side), findLaterPassedPawn(line, side), findLaterPawnEndgame(line, side),
          findInvadingKing(line, side), findMoreDevelopment(line, side), findGainedTime(side)}) {
        if (found)
            reasons.push_back(*found);
    }
    return reasons;
}

int worthWonIn(const PlayedLine &line, Color side)
{
    return lastingGain(line.positions(), line.earlier(), side, kHorizon).gain.worth;
}

std::optional<Reason> findDoubledPawns(const PlayedLine &line)
{
    const std::size_t end = std::min(line.positions().size(), kHorizon + 1);
    const Position &last = line.positions()[end - 1];
    for (int file = 0; file < 8; ++file) {
        const std::vector<PlacedPiece> pawns = pawnsOnFile(last, line.player(), file);
        if (pawns.size() != 2 || pawnsOnFile(line.before(), line.player(), file).size() > 1)
            continue;
        for (std::size_t index = 0; index < end; ++index) {
            const Move &move = index == 0 ? line.move() : line.continuation()[index - 1];
            const Position &before = index == 0 ? line.before() : line.positions()[index - 1];
            if (index % 2 == 0 && move.to.file() == file && move.from.file() != file
                && before.pieceAt(move.from)->type == PieceType::Pawn)
                return Reason{.motif = Motif::DoubledPawns, .player = line.player(), .pieces = pawns,
                              .move = MoveInPosition{before, move}};
        }
    }
    return std::nullopt;
}

} // namespace core
