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

int piecesOn(const Position &position)
{
    int count = 0;
    for (std::uint8_t index = 0; index < 64; ++index)
        count += position.pieceAt(Square{index}).has_value();
    return count;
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

// The positions since the exchange began that was still running before the line. What was captured earlier decides
// whether there is a gain at all, but it is not part of what the line wins.
std::span<const Position> runningExchange(std::span<const Position> earlier)
{
    std::size_t first = earlier.size() - 1;
    while (first > 0 && piecesOn(earlier[first - 1]) != piecesOn(earlier[first]))
        --first;
    return earlier.subspan(first);
}

Difference minus(Difference difference, const Difference &other)
{
    std::ranges::transform(difference, other, difference.begin(), std::minus{});
    return difference;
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
    const Start start = bestOf(earlier, player);
    const Start begin = bestOf(runningExchange(earlier), player);
    GainAlongLine result;
    result.start = begin.worth;
    MaterialGain &least = result.gain;
    int leastWorth = 0; // compared with start
    for (std::size_t index = 0; index < line.size(); ++index) {
        const Position &position = line[index];
        const bool last = index + 1 == line.size();
        const int open = winnableMaterial(position);
        const bool mated = position.inCheck() && position.legalMoves().empty();
        if (!last && !mated && (open > 0 || position.inCheck()))
            continue;
        result.quiet.push_back(index);
        const Difference difference = differenceOn(position, player);
        // The line may end in the middle of an exchange.
        const int lost = open > 0 && position.sideToMove() != player ? open : 0;
        const int worth = worthOf(minus(difference, start.difference)) - lost;
        if (worth <= 0) {
            if (leastWorth > 0)
                return {};
        } else if (leastWorth == 0 || worth < leastWorth) {
            if (leastWorth == 0)
                result.position = index;
            leastWorth = worth;
            const MaterialGain gain = namedGain(minus(difference, begin.difference));
            least = lost > 0 ? MaterialGain{.worth = gain.worth - lost} : gain;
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
        answers.push_back(index);
        least.push_back(differenceOn(line[index], side));
    }
    for (std::size_t index = least.size(); index-- > 1;) {
        if (worthOf(least[index]) < worthOf(least[index - 1]))
            least[index - 1] = least[index];
    }
    // The last answer alone proves nothing, because nobody knows how it goes on.
    std::size_t latest = answers.size() < 2 ? 0 : answers.size() - 2;
    while (latest > 0 && answers[latest] > until + 1)
        --latest;
    if (answers.size() < 2 || worthOf(least[latest]) <= start.worth)
        return gainAlong(line, earlier, side);
    std::size_t first = latest;
    while (first > 0 && worthOf(least[first - 1]) == worthOf(least[latest]))
        --first;
    const Start begin = bestOf(runningExchange(earlier), side);
    return {.gain = namedGain(minus(least[latest], begin.difference)), .start = begin.worth,
            .position = answers[first] == 0 ? 0 : answers[first] - 1};
}

} // namespace core
