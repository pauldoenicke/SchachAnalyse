// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace core {

namespace {

// Long exchanges are over by then. The limit only keeps wild positions fast.
constexpr int kMaxCaptures = 8;
// Four moves of the player and the replies: enough for a fork that the opponent delays by a counterattack.
constexpr std::size_t kShamPlies = 9;

// Material in pawns, and what is behind it: captured pieces, and new ones from promotions.
struct Material
{
    int total = 0;
    int pieces = 0;
    int promoted = 0;

    auto operator<=>(const Material &) const = default;
    Material operator-() const { return {-total, -pieces, -promoted}; }
    Material operator+(const Material &other) const
    {
        return {total + other.total, pieces + other.pieces, promoted + other.promoted};
    }
    Material operator-(const Material &other) const { return *this + -other; }
};

Material captureOf(PieceType type)
{
    return {pieceValue(type), type == PieceType::Pawn ? 0 : pieceValue(type)};
}

Material gainOf(const Position &position, const Move &move)
{
    Material gain;
    if (const std::optional<Piece> captured = position.pieceAt(move.to))
        gain = captureOf(captured->type);
    else if (position.pieceAt(move.from)->type == PieceType::Pawn && move.from.file() != move.to.file())
        gain = captureOf(PieceType::Pawn); // en passant
    if (move.promotion)
        gain = gain + Material{pieceValue(*move.promotion) - pieceValue(PieceType::Pawn), 0, pieceValue(*move.promotion)};
    return gain;
}

// Best that the side to move can win by captures and promotions alone. It may also stop at any time.
Material settle(const Position &position, Material alpha, Material beta, int captures)
{
    Material best;
    if (captures == 0 || best >= beta)
        return best;
    alpha = std::max(alpha, best);

    std::vector<std::pair<Material, Move>> candidates;
    for (const Move &move : position.legalMoves()) {
        if (const Material gain = gainOf(position, move); gain > Material{})
            candidates.emplace_back(gain, move);
    }
    std::ranges::stable_sort(candidates, std::greater{}, &std::pair<Material, Move>::first);
    for (const auto &[gain, move] : candidates) {
        const Material value = gain - settle(*position.after(move), gain - beta, gain - alpha, captures - 1);
        best = std::max(best, value);
        alpha = std::max(alpha, best);
        if (best >= beta)
            break;
    }
    return best;
}

Material settle(const Position &position)
{
    constexpr Material kAll{1000, 0, 0};
    return settle(position, -kAll, kAll, kMaxCaptures);
}

Material outcomeOf(const Position &position, const Move &move)
{
    return gainOf(position, move) - settle(*position.after(move));
}

// A new queen of the opponent is no loss of a piece, and neither is the loss of one's own new queen.
bool losesPiece(const Material &outcome)
{
    return outcome.total < 0 && outcome.pieces + std::max(outcome.promoted, 0) <= -2;
}

// Does the reply take on a square where the opponent wins the most? Other pieces may hang as well, but whoever
// takes a smaller one has not accepted the offer.
bool acceptsOffer(const Position &position, const Move &reply)
{
    if (!position.after(reply) || gainOf(position, reply) == Material{})
        return false;
    Material most;
    Material onSquare;
    for (const Move &move : position.legalMoves()) {
        if (gainOf(position, move) == Material{})
            continue;
        const Material outcome = outcomeOf(position, move);
        most = std::max(most, outcome);
        if (move.to == reply.to)
            onSquare = std::max(onSquare, outcome);
    }
    return onSquare == most;
}

} // namespace

int pieceValue(PieceType type)
{
    switch (type) {
    case PieceType::Pawn: return 1;
    case PieceType::Knight:
    case PieceType::Bishop: return 3;
    case PieceType::Rook: return 5;
    case PieceType::Queen: return 9;
    case PieceType::King: break;
    }
    return 0;
}

int winnableMaterial(const Position &position)
{
    return settle(position).total;
}

int materialGain(const Position &position, const Move &move)
{
    return outcomeOf(position, move).total;
}

bool offersPiece(const Position &position, const Move &move)
{
    return losesPiece(outcomeOf(position, move)) && std::ranges::any_of(position.legalMoves(), [&](const Move &other) {
        return other != move && !losesPiece(outcomeOf(position, other));
    });
}

bool regainsMaterial(const Position &position, const Move &move, std::span<const Move> line)
{
    Position current = *position.after(move);
    if (line.empty() || !acceptsOffer(current, line.front()))
        return false;
    Material balance = gainOf(position, move);
    bool playerMoves = false;
    for (const Move &next : line.first(std::min(line.size(), kShamPlies))) {
        const std::optional<Position> after = current.after(next);
        if (!after)
            break;
        balance = playerMoves ? balance + gainOf(current, next) : balance - gainOf(current, next);
        playerMoves = !playerMoves;
        current = *after;
    }
    // The line may end in the middle of an exchange.
    balance = playerMoves ? balance + settle(current) : balance - settle(current);
    return balance.total >= 0;
}

} // namespace core
