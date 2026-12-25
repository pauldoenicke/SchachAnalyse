// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <optional>
#include <string>
#include <vector>

namespace room {

// Limits of what one app shows the other. Whatever goes beyond them is not shared.
inline constexpr int kLongestSharedLine = 256; // half-moves after the main line
inline constexpr int kMostMarks = 64; // squares, and the same number of arrows
inline constexpr int kMarkColors = 8;

// A square (from == to) or an arrow that the user has drawn. squares count from 0 for a1 to 63 for h8.
struct Mark
{
    int from = 0;
    int to = 0;
    int color = 0; // index into the palette of the theme

    bool operator==(const Mark &) const = default;
};

// What the board of the leading app shows: a position of the finished game or of a line that the leader plays from
// there, and the drawings on it. The orientation of the board is not part of it, every app keeps its own.
struct SharedView
{
    int ply = 0; // position of the main line where the line begins, 0 for the start
    std::vector<std::string> line = {}; // UCI, empty in the main line itself
    std::vector<Mark> squares = {};
    std::vector<Mark> arrows = {};

    bool operator==(const SharedView &) const = default;
};

// The position after ply half-moves of the main line and then the line. Empty if ply is out of range, a move is not
// legal there or the line is too long.
std::optional<core::Position> sharedPosition(const core::Game &game, int ply, const std::vector<std::string> &line);

// Whether the view belongs to this game and can be shown: a position that exists, marks on the board, within the limits.
bool fits(const core::Game &game, const SharedView &view);

} // namespace room
