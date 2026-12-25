// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/presentation/shared_view.h"

#include "core/notation/uci.h"

#include <algorithm>

namespace room {

namespace {

bool isSquare(int square)
{
    return square >= 0 && square < 64;
}

bool fits(const Mark &mark, bool isArrow)
{
    return isSquare(mark.from) && isSquare(mark.to) && (mark.from != mark.to) == isArrow && mark.color >= 0
        && mark.color < kMarkColors;
}

} // namespace

std::optional<core::Position> sharedPosition(const core::Game &game, int ply, const std::vector<std::string> &line)
{
    const std::vector<core::Game::NodeId> &mainLine = game.mainLine();
    if (ply < 0 || ply >= std::ssize(mainLine) || std::ssize(line) > kLongestSharedLine)
        return std::nullopt;
    core::Position position = game.node(mainLine[static_cast<std::size_t>(ply)]).position;
    for (const std::string &text : line) {
        const std::optional<core::Move> move = core::readUci(position, text);
        if (!move)
            return std::nullopt;
        position = *position.after(*move);
    }
    return position;
}

bool fits(const core::Game &game, const SharedView &view)
{
    return std::ssize(view.squares) <= kMostMarks && std::ssize(view.arrows) <= kMostMarks
        && std::ranges::all_of(view.squares, [](const Mark &mark) { return fits(mark, false); })
        && std::ranges::all_of(view.arrows, [](const Mark &mark) { return fits(mark, true); })
        && sharedPosition(game, view.ply, view.line).has_value();
}

} // namespace room
