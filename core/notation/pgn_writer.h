// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <string>
#include <vector>

namespace core {

// Analysis after the last played move is written as a variation of that move, for example
// "1. e4 (1. e4 e5) *", and analysis of a game without played moves as "(1. e4 e5) *". This way it does not
// count as played when read back.
std::string writePgn(const Game &game);
std::string writePgn(const std::vector<Game> &games);

} // namespace core
