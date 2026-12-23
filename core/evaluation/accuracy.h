// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/score.h"

#include <optional>
#include <span>

// Accuracy as calculated by Lichess, https://github.com/lichess-org/lila, commit a4c507b,
// modules/analyse/src/main/AccuracyPercent.scala. The winning chances are from scalachess, commit 952c527,
// core/src/main/scala/eval.scala. The formula of Chess.com (CAPS2) is secret.
namespace core {

// White's chances from 0 to 100. Unlike expectedPoints() it ignores the rating and never gets closer to the
// limits than with an advantage of ten pawns. Mate counts the same.
double winPercent(const Score &score);

// From 0 to 100. Both values are the chances of the player who moved.
double moveAccuracy(double winPercentBefore, double winPercentAfter);

struct GameAccuracy
{
    std::optional<double> white; // empty without a move
    std::optional<double> black;
};

// winPercents: White's chances in every position from the start on, so one more than there are moves.
// Mean of two values: the average in which moves weigh more in volatile phases of the game, and the harmonic
// mean, which punishes single bad moves.
GameAccuracy gameAccuracy(std::span<const double> winPercents, Color firstToMove);

} // namespace core
