// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/move_path.h"

#include "core/notation/uci.h"

#include <utility>

bool MovePath::leadsThrough(const core::Game &game) const
{
    return node >= 0 && game.contains(static_cast<core::Game::NodeId>(node)) && count >= 0
        && std::cmp_less_equal(count, movesIn(game).size());
}

std::vector<core::Move> MovePath::movesIn(const core::Game &game) const
{
    std::vector<core::Move> line;
    core::Position position = game.node(static_cast<core::Game::NodeId>(node)).position;
    for (const QString &text : moves) {
        const std::optional<core::Move> move = core::readUci(position, text.toStdString());
        if (!move)
            break;
        line.push_back(*move);
        position = *position.after(*move);
    }
    return line;
}
