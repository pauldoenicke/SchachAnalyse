// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <optional>
#include <string_view>

// Openings from https://github.com/lichess-org/chess-openings, looked up by position. The order of the moves
// that led there does not matter. The first call builds the table and takes some milliseconds.
namespace core {

struct Opening
{
    std::string_view eco; // for example C41
    std::string_view name; // English, for example Philidor Defense
};

// Does the position occur in one of the listed openings, including on the way to a named position?
bool isTheory(const Position &position);

// Empty if the position itself has no name.
std::optional<Opening> findOpening(const Position &position);

} // namespace core
