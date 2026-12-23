// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/material_gain.h"

#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <array>
#include <functional>
#include <utility>

namespace core {

namespace {

// Pawns, minor pieces, rooks and queens. Knights and bishops count the same.
using Difference = std::array<int, 4>;

constexpr std::array<int, 4> kWorth{1, 3, 5, 9};

Difference differenceOn(const Position &position, Color player)
{
    Difference difference{};
    for (std::uint8_t index = 0; index < 64; ++index) {
        const std::optional<Piece> piece = position.pieceAt(Square{index});
        if (!piece || piece->type == PieceType::King)
            continue;
        const std::size_t kind = piece->type == PieceType::Pawn ? 0
            : piece->type == PieceType::Rook                    ? 2
            : piece->type == PieceType::Queen                   ? 3
                                                                : 1;
        difference[kind] += piece->color == player ? 1 : -1;
    }
    return difference;
}

int worthOf(const Difference &difference)
{
    int worth = 0;
    for (std::size_t kind = 0; kind < difference.size(); ++kind)
        worth += difference[kind] * kWorth[kind];
    return worth;
}

MaterialGain namedGain(const Difference &difference)
{
    using enum MaterialGain::Amount;
    static constexpr std::pair<Difference, MaterialGain::Amount> kNamed[] = {
        {{1, 0, 0, 0}, Pawn},      {{2, 0, 0, 0}, TwoPawns}, {{0, 1, 0, 0}, MinorPiece},
        {{0, -1, 1, 0}, Exchange}, {{0, 0, 1, 0}, Rook},     {{0, 0, 0, 1}, Queen},
    };
    const int worth = worthOf(difference);
    if (worth <= 0)
        return {};
    const auto named = std::ranges::find(kNamed, difference, &std::pair<Difference, MaterialGain::Amount>::first);
    return {named == std::end(kNamed) ? Other : named->second, worth};
}

} // namespace

MaterialGain gainOf(PieceType type)
{
    using enum MaterialGain::Amount;
    switch (type) {
    case PieceType::Pawn: return {Pawn, 1};
    case PieceType::Knight:
    case PieceType::Bishop: return {MinorPiece, 3};
    case PieceType::Rook: return {Rook, 5};
    case PieceType::Queen: return {Queen, 9};
    case PieceType::King: break;
    }
    return {};
}

int materialBalance(const Position &position, Color player)
{
    return worthOf(differenceOn(position, player));
}

GainAlongLine gainAlong(std::span<const Position> line, std::span<const Position> earlier, Color player)
{
    Difference start{};
    int most = -1000;
    for (const Position &position : earlier) {
        const Difference difference = differenceOn(position, player);
        if (worthOf(difference) >= most) {
            most = worthOf(difference);
            start = difference;
        }
    }

    GainAlongLine result;
    result.start = most;
    MaterialGain &least = result.gain;
    for (std::size_t index = 0; index < line.size(); ++index) {
        const Position &position = line[index];
        const bool last = index + 1 == line.size();
        const int open = winnableMaterial(position);
        const bool mated = position.inCheck() && position.legalMoves().empty();
        if (!last && !mated && (open > 0 || position.inCheck()))
            continue;
        result.quiet.push_back(index);
        Difference difference = differenceOn(position, player);
        std::ranges::transform(difference, start, difference.begin(), std::minus{});
        MaterialGain gain = namedGain(difference);
        // The line may end in the middle of an exchange.
        if (open > 0 && position.sideToMove() != player)
            gain = {MaterialGain::Amount::Other, gain.pawns - open};
        if (gain.pawns <= 0) {
            if (least.pawns > 0)
                return {};
        } else if (least.pawns == 0 || gain.pawns < least.pawns) {
            if (least.pawns == 0)
                result.position = index;
            least = gain;
        }
    }
    return result;
}

} // namespace core
