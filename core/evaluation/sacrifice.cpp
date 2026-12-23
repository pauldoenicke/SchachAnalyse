// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace core {

namespace {

// Long exchanges are over by then. The limit only keeps wild positions fast.
constexpr int kMaxCaptures = 8;
// Two moves of the player and the replies: enough for a fork or a discovered attack.
constexpr std::size_t kShamPlies = 5;

// Material in pawns, and the share of the pieces in it.
struct Material
{
    int total = 0;
    int pieces = 0;

    auto operator<=>(const Material &) const = default;
    Material operator-() const { return {-total, -pieces}; }
    Material operator+(const Material &other) const { return {total + other.total, pieces + other.pieces}; }
    Material operator-(const Material &other) const { return *this + -other; }
};

Material valueOf(PieceType type)
{
    switch (type) {
    case PieceType::Pawn: return {1, 0};
    case PieceType::Knight:
    case PieceType::Bishop: return {3, 3};
    case PieceType::Rook: return {5, 5};
    case PieceType::Queen: return {9, 9};
    case PieceType::King: break;
    }
    return {};
}

Material gainOf(const Position &position, const Move &move)
{
    Material gain;
    if (const std::optional<Piece> captured = position.pieceAt(move.to))
        gain = valueOf(captured->type);
    else if (position.pieceAt(move.from)->type == PieceType::Pawn && move.from.file() != move.to.file())
        gain = valueOf(PieceType::Pawn); // en passant
    if (move.promotion)
        gain = gain + valueOf(*move.promotion) - valueOf(PieceType::Pawn);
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
    constexpr Material kAll{1000, 1000};
    return settle(position, -kAll, kAll, kMaxCaptures);
}

Material outcomeOf(const Position &position, const Move &move)
{
    return gainOf(position, move) - settle(*position.after(move));
}

bool losesPiece(const Material &outcome)
{
    return outcome.total < 0 && outcome.pieces <= -2;
}

} // namespace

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
    Material balance = gainOf(position, move);
    Position current = *position.after(move);
    bool accepted = false;
    bool captured = false;
    bool playerMoves = false;
    for (const Move &next : line.first(std::min(line.size(), kShamPlies))) {
        const std::optional<Position> after = current.after(next);
        if (!after)
            break;
        const Material gain = gainOf(current, next);
        balance = playerMoves ? balance + gain : balance - gain;
        captured = gain != Material{};
        // If the opponent does something else first, the line says nothing about taking the piece.
        if (!accepted && !losesPiece(balance))
            return false;
        accepted = true;
        playerMoves = !playerMoves;
        current = *after;
    }
    // The line may end in the middle of an exchange. Anything else that the player could take by then was
    // not worth taking.
    if (!playerMoves)
        balance = balance - settle(current);
    else if (captured)
        balance = balance + settle(current);
    return accepted && balance.total >= 0;
}

} // namespace core
