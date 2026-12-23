// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/expected_points.h"

#include <algorithm>
#include <cmath>

namespace core {

namespace {

constexpr double kSlope = 0.00368208; // per centipawn, for kReferenceRating and without a rating
constexpr double kLowestSlope = 0.002;
constexpr double kHighestSlope = 0.0038;
constexpr int kReferenceRating = 2300;
// The source gives no rating for the lowest slope. Its data begin at 1000.
constexpr int kLowestRating = 1000;

double slopeFor(std::optional<int> rating)
{
    if (!rating)
        return kSlope;
    const double perPoint = (kSlope - kLowestSlope) / (kReferenceRating - kLowestRating);
    return std::clamp(kLowestSlope + perPoint * (*rating - kLowestRating), kLowestSlope, kHighestSlope);
}

} // namespace

double expectedPoints(const Score &score, Color player, std::optional<int> rating)
{
    if (const Mate *mate = std::get_if<Mate>(&score))
        return mate->winner == player ? 1 : 0;
    const int white = std::get<Centipawns>(score).value;
    return 1 / (1 + std::exp(-slopeFor(rating) * (player == Color::White ? white : -white)));
}

} // namespace core
