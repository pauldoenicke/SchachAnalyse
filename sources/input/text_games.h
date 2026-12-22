// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/archive_parser.h"
#include "sources/loaded_game.h"

#include <QString>

// Running games from Chess.com are left out. For all other open games the user interface decides
// what is allowed, see core::Game::isFinished().
LoadResult readPgnText(const QString &text);

// A game without moves that begins with the position
LoadResult readFenText(const QString &text);

// Refuses variants and anything that has not certainly ended. Aborted games are accepted, but have no
// result, so core::Game::isFinished() is false.
LoadResult readArchivedGame(const ArchivedGame &archived);
