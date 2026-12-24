// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/move_name.h"

#include "game/move_text.h"

#include <QStringList>

QString moveName(const core::MoveInPosition &move)
{
    return movesText(move, {}, 1);
}

QString movesText(const core::MoveInPosition &first, const std::vector<core::Move> &continuation, std::size_t most)
{
    // A game of its own, because moveText() reads the moves of a game.
    core::Game game(first.position);
    std::optional<core::Game::NodeId> id = game.explore(core::Game::kStart, first.move);
    QStringList names;
    for (std::size_t index = 0; id; ++index) {
        names << moveText(game, *id);
        if (index + 1 >= most || index >= continuation.size())
            break;
        id = game.explore(*id, continuation[index]);
    }
    return names.join(u' ');
}
