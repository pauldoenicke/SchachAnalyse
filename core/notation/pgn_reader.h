// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "core/notation/fen.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace core {

enum class PgnProblem {
    // Reading stops here.
    TextTooLong,
    TooManyElements,
    // The game is missing from the output.
    UnsupportedVariant, // detail names the variant.
    InvalidStartPosition, // fenError gives the reason.
    UnclosedComment,
    UnclosedVariation,
    UnexpectedVariationEnd,
    // In the main line the game is missing, in a variation only the rest of it. detail names the move.
    MalformedMove,
    IllegalMove,
    AmbiguousMove,
    // Only this variation is missing.
    VariationWithoutMove, // It begins inside another variation before the first move of that one.
    // Only this piece of information is missing.
    MalformedHeader, // If this could change the moves, the game is missing too.
    TooManyHeaders,
    UnknownSymbol,
    UnexpectedResult, // result inside a variation
    // The game is complete, but its result is uncertain.
    MissingResult, // Missing at the end, the header applies.
    ContradictoryResult, // Header and end contradict each other, the game counts as open.
};

struct PgnIssue
{
    PgnProblem problem;
    bool gameRejected;
    int game; // from 1, counting all games in the text, 0 if unrelated to a game
    int line; // from 1
    int column; // from 1, in bytes
    std::string detail;
    FenError fenError = FenError::None;
};

struct PgnContent
{
    std::vector<Game> games;
    std::vector<PgnIssue> issues;
};

// PGN often comes from strangers. The limits keep memory and time low.
constexpr std::size_t kMaxPgnBytes = 32 * 1024 * 1024;
constexpr int kMaxPgnElements = 500'000; // games, moves, headers and issues combined
constexpr int kMaxPgnHeaders = 200; // per game

// Expects UTF-8. Never aborts: everything readable is in games, the rest in issues.
PgnContent readPgn(std::string_view text);

} // namespace core
