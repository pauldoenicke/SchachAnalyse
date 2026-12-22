// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "sources/game_summary.h"
#include "sources/source_error.h"

#include <QList>

#include <optional>
#include <vector>

// A game that is ready to be shown.
struct LoadedGame {
    core::Game game;
    std::optional<GameSummary> summary = {}; // only for games from Chess.com
};

struct LoadResult {
    QList<LoadedGame> games = {};
    std::optional<SourceError> error = {}; // only if there is no game
    std::vector<core::PgnIssue> issues = {}; // what could not be read, even if there are games
    int runningGames = 0; // left out, because a running game on Chess.com must not be analyzed
};
