// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/material_gain.h"

#include "core/evaluation/sacrifice.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>

namespace core {

namespace {

// Pawns, knights, bishops, rooks and queens
using Difference = std::array<int, 5>;

constexpr std::array kTypes{PieceType::Pawn, PieceType::Knight, PieceType::Bishop, PieceType::Rook, PieceType::Queen};

Difference differenceOn(const Position &position, Color player)
{
    Difference difference{};
    for (std::uint8_t index = 0; index < 64; ++index) {
        const std::optional<Piece> piece = position.pieceAt(Square{index});
        const auto kind = piece ? std::ranges::find(kTypes, piece->type) : kTypes.end();
        if (kind != kTypes.end())
            difference[kind - kTypes.begin()] += piece->color == player ? 1 : -1;
    }
    return difference;
}

int worthOf(const Difference &difference)
{
    int worth = 0;
    for (std::size_t kind = 0; kind < difference.size(); ++kind)
        worth += difference[kind] * pieceValue(kTypes[kind]);
    return worth;
}

MaterialGain namedGain(const Difference &difference)
{
    const int worth = worthOf(difference);
    if (worth <= 0)
        return {};
    auto [pawns, knights, bishops, rooks, queens] = difference;
    // A bishop for a knight is an even trade.
    const int traded = knights * bishops < 0 ? std::min(std::abs(knights), std::abs(bishops)) : 0;
    knights += knights < 0 ? traded : -traded;
    bishops += bishops < 0 ? traded : -traded;
    return {worth, pawns, knights, bishops, rooks, queens};
}

struct Start
{
    Difference difference{};
    int worth = -1000;
};

// The position in which the side had the most
Start bestOf(std::span<const Position> positions, Color side)
{
    Start best;
    for (const Position &position : positions) {
        const Difference difference = differenceOn(position, side);
        if (worthOf(difference) >= best.worth)
            best = {difference, worthOf(difference)};
    }
    return best;
}

} // namespace

MaterialGain gainOf(PieceType type)
{
    Difference difference{};
    if (const auto kind = std::ranges::find(kTypes, type); kind != kTypes.end())
        difference[kind - kTypes.begin()] = 1;
    return namedGain(difference);
}

int materialBalance(const Position &position, Color player)
{
    return worthOf(differenceOn(position, player));
}

GainAlongLine gainAlong(std::span<const Position> line, std::span<const Position> earlier, Color player)
{
    const auto [start, most] = bestOf(earlier, player);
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
            gain = {.worth = gain.worth - open};
        if (gain.worth <= 0) {
            if (least.worth > 0)
                return {};
        } else if (least.worth == 0 || gain.worth < least.worth) {
            if (least.worth == 0)
                result.position = index;
            least = gain;
        }
    }
    return result;
}

GainAlongLine lastingGain(std::span<const Position> line, std::span<const Position> earlier, Color side, std::size_t until)
{
    const Start start = bestOf(earlier, side);
    // Only positions after an answer of the other side, which could have taken back there.
    std::vector<std::size_t> answers;
    std::vector<Difference> least; // from this answer to the end of the line
    for (std::size_t index = 0; index < line.size(); ++index) {
        if (line[index].sideToMove() != side)
            continue;
        Difference difference = differenceOn(line[index], side);
        std::ranges::transform(difference, start.difference, difference.begin(), std::minus{});
        answers.push_back(index);
        least.push_back(difference);
    }
    for (std::size_t index = least.size(); index-- > 1;) {
        if (worthOf(least[index]) < worthOf(least[index - 1]))
            least[index - 1] = least[index];
    }
    // The last answer alone proves nothing, because nobody knows how it goes on.
    std::size_t latest = answers.size() < 2 ? 0 : answers.size() - 2;
    while (latest > 0 && answers[latest] > until + 1)
        --latest;
    if (answers.size() < 2 || worthOf(least[latest]) <= 0)
        return gainAlong(line, earlier, side);
    std::size_t first = latest;
    while (first > 0 && worthOf(least[first - 1]) == worthOf(least[latest]))
        --first;
    return {.gain = namedGain(least[latest]), .start = start.worth, .position = answers[first] == 0 ? 0 : answers[first] - 1};
}

} // namespace core
