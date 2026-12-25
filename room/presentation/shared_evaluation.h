// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <string>
#include <vector>

namespace room {

// Limits for the results of an engine that one app shares with the other
inline constexpr int kMostSharedVariations = 5;
inline constexpr int kLongestSharedVariation = 32; // half-moves, more than any explanation uses
inline constexpr int kMostEvaluationsPerMessage = 16;
inline constexpr int kHighestCentipawns = 100'000;
inline constexpr int kLongestMate = 1'000;
inline constexpr int kDeepestSearch = 1'000;

// From White's point of view
struct SharedScore
{
    bool isMate = false;
    int value = 0; // centipawns, or moves until the mate
    bool whiteMates = false; // only for a mate

    bool operator==(const SharedScore &) const = default;
};

struct SharedVariation
{
    SharedScore score;
    std::vector<std::string> moves = {}; // UCI, empty if the game has ended in the position

    bool operator==(const SharedVariation &) const = default;
};

// The evaluation of one position, as the engine of the other app has found it. Positions of the game (forGame) decide
// about classes, accuracy and coach, so both apps show the same ones. All others are positions that the leader shows.
struct SharedEvaluation
{
    int ply = 0; // as in SharedView
    std::vector<std::string> line = {}; // always empty for the game
    bool forGame = true;
    int depth = 0;
    std::vector<SharedVariation> variations = {}; // best first, at least one

    bool operator==(const SharedEvaluation &) const = default;
};

// Whether it belongs to a position of this game or a line from there, with legal moves and within the limits.
bool fits(const core::Game &game, const SharedEvaluation &evaluation);

} // namespace room
