// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/piece.h"

#include <variant>

namespace core {

struct Centipawns
{
    int value = 0; // positive: White is better

    bool operator==(const Centipawns &) const = default;
};

struct Mate
{
    int moves = 0; // 0: the mate is already on the board.
    Color winner = Color::White;

    bool operator==(const Mate &) const = default;
};

using Score = std::variant<Centipawns, Mate>;

} // namespace core
