// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"
#include "engine/search_line.h"

// Reads single lines from the engine. Incomplete or nonsensical lines yield nothing.
namespace UciParser {

// From "Stockfish 19".
EngineIdentity identity(const QString &text);

// Takes over "option name … type spin …" for Threads, Hash and MultiPV.
void readOption(const QString &line, EngineLimits &limits);

// "info …" with a score.
std::optional<SearchLine> searchLine(const QString &line);

// "bestmove …", empty for "bestmove (none)".
std::optional<QString> bestMove(const QString &line);

} // namespace UciParser
