// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/attacks.h"

#include "core/notation/fen.h"

#include <algorithm>
#include <cstdlib>
#include <span>
#include <string>

namespace core {

namespace {

struct Step
{
    int file;
    int rank;
};

constexpr Step kKnightSteps[] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
// First the diagonals, then the straight lines
constexpr Step kLines[] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}, {0, 1}, {1, 0}, {0, -1}, {-1, 0}};

std::optional<Square> neighbor(Square from, Step step)
{
    const int file = from.file() + step.file;
    const int rank = from.rank() + step.rank;
    if (file < 0 || file > 7 || rank < 0 || rank > 7)
        return std::nullopt;
    return Square::at(file, rank);
}

std::span<const Step> linesOf(PieceType type)
{
    const std::span<const Step> all(kLines);
    switch (type) {
    case PieceType::Bishop: return all.first(4);
    case PieceType::Rook: return all.last(4);
    case PieceType::Queen: return all;
    default: return {};
    }
}

} // namespace

std::vector<PlacedPiece> piecesOf(const Position &position, Color color)
{
    std::vector<PlacedPiece> pieces;
    for (std::uint8_t index = 0; index < 64; ++index) {
        const std::optional<Piece> piece = position.pieceAt(Square{index});
        if (piece && piece->color == color)
            pieces.push_back({*piece, Square{index}});
    }
    return pieces;
}

std::vector<Square> attackedSquares(const Position &position, Square from)
{
    std::vector<Square> squares;
    const std::optional<Piece> piece = position.pieceAt(from);
    if (!piece)
        return squares;
    const auto add = [&](Step step) {
        if (const std::optional<Square> square = neighbor(from, step))
            squares.push_back(*square);
    };
    if (piece->type == PieceType::Pawn) {
        const int forward = piece->color == Color::White ? 1 : -1;
        add({-1, forward});
        add({1, forward});
    } else if (piece->type == PieceType::Knight) {
        std::ranges::for_each(kKnightSteps, add);
    } else if (piece->type == PieceType::King) {
        std::ranges::for_each(kLines, add);
    }
    for (const Step step : linesOf(piece->type)) {
        for (std::optional<Square> square = neighbor(from, step); square; square = neighbor(*square, step)) {
            squares.push_back(*square);
            if (position.pieceAt(*square))
                break;
        }
    }
    return squares;
}

bool attacks(const Position &position, Square from, Square target)
{
    return std::ranges::count(attackedSquares(position, from), target) > 0;
}

std::vector<PlacedPiece> attackersOf(const Position &position, Square target, Color by)
{
    std::vector<PlacedPiece> attackers = piecesOf(position, by);
    std::erase_if(attackers, [&](const PlacedPiece &placed) { return !attacks(position, placed.square, target); });
    return attackers;
}

std::optional<PlacedPiece> pieceBehind(const Position &position, Square attacker, Square attacked)
{
    const std::optional<Piece> piece = position.pieceAt(attacker);
    if (!piece || linesOf(piece->type).empty() || !attacks(position, attacker, attacked))
        return std::nullopt;
    const auto sign = [](int value) { return (value > 0) - (value < 0); };
    const Step step{sign(attacked.file() - attacker.file()), sign(attacked.rank() - attacker.rank())};
    for (std::optional<Square> square = neighbor(attacked, step); square; square = neighbor(*square, step)) {
        if (const std::optional<Piece> behind = position.pieceAt(*square))
            return PlacedPiece{*behind, *square};
    }
    return std::nullopt;
}

std::optional<Position> withTurnPassed(const Position &position)
{
    if (position.inCheck())
        return std::nullopt;
    std::string fen = position.fen();
    const std::size_t side = fen.find(' ') + 1;
    fen[side] = fen[side] == 'w' ? 'b' : 'w';
    const std::size_t enPassant = fen.find(' ', side + 2) + 1;
    fen.replace(enPassant, fen.find(' ', enPassant) - enPassant, "-");
    return readFen(fen).position;
}

} // namespace core
