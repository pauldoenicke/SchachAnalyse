// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/accuracy.h"

#include <algorithm>
#include <cmath>

namespace core {

namespace {

constexpr int kCeiling = 1000; // centipawns
constexpr double kSlope = 0.00368208;

double standardDeviation(std::span<const double> values)
{
    double sum = 0;
    for (const double value : values)
        sum += value;
    const double mean = sum / static_cast<double>(values.size());
    double squares = 0;
    for (const double value : values)
        squares += (value - mean) * (value - mean);
    return std::sqrt(squares / static_cast<double>(values.size()));
}

struct Sums
{
    double weighted = 0;
    double weights = 0;
    double inverse = 0;
    int moves = 0;

    void add(double accuracy, double weight)
    {
        weighted += accuracy * weight;
        weights += weight;
        inverse += 1 / std::max(1.0, accuracy);
        ++moves;
    }

    std::optional<double> result() const
    {
        if (moves == 0)
            return std::nullopt;
        return (weighted / weights + moves / inverse) / 2;
    }
};

} // namespace

double winPercent(const Score &score)
{
    int centipawns = 0;
    if (const Mate *mate = std::get_if<Mate>(&score))
        centipawns = mate->winner == Color::White ? kCeiling : -kCeiling;
    else
        centipawns = std::clamp(std::get<Centipawns>(score).value, -kCeiling, kCeiling);
    return 100 / (1 + std::exp(-kSlope * centipawns));
}

double moveAccuracy(double winPercentBefore, double winPercentAfter)
{
    if (winPercentAfter >= winPercentBefore)
        return 100;
    const double loss = winPercentBefore - winPercentAfter;
    const double raw = 103.1668100711649 * std::exp(-0.04354415386753951 * loss) - 3.166924740191411;
    // One point as a bonus, because the analysis is not perfect either.
    return std::clamp(raw + 1, 0.0, 100.0);
}

GameAccuracy gameAccuracy(std::span<const double> winPercents, Color firstToMove)
{
    if (winPercents.size() < 2)
        return {};
    const std::size_t moves = winPercents.size() - 1;
    const std::size_t window = std::clamp<std::size_t>(moves / 10, 2, 8);

    Sums white;
    Sums black;
    for (std::size_t i = 0; i < moves; ++i) {
        // The first moves share the first window, afterwards it ends right after the move.
        const std::size_t first = i + 2 > window ? i + 2 - window : 0;
        const double weight = std::clamp(standardDeviation(winPercents.subspan(first, window)), 0.5, 12.0);
        const double before = winPercents[i];
        const double after = winPercents[i + 1];
        if ((i % 2 == 0) == (firstToMove == Color::White))
            white.add(moveAccuracy(before, after), weight);
        else
            black.add(moveAccuracy(100 - before, 100 - after), weight);
    }
    return {white.result(), black.result()};
}

} // namespace core
