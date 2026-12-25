// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "board/board_drawing.h"
#include "core/game/game.h"
#include "game/move_path.h"
#include "room/presentation/shared_view.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

// Positions and shapes of the board as a presentation shares them: a position of the main line, and the moves that
// lead from there to the shown one.

struct SharedPlace
{
    int ply = 0;
    std::vector<std::string> line;
};

// Where the position is in the game. Empty if the way from the main line is too long to share.
std::optional<SharedPlace> sharedPlace(const core::Game &game, core::Game::NodeId node);
// The position that is already in the game, without adding anything
std::optional<core::Game::NodeId> nodeAt(const core::Game &game, int ply, const std::vector<std::string> &line);

// What the board shows, with as many shapes as can be shared
std::optional<room::SharedView> sharedView(const core::Game &game, core::Game::NodeId node, const BoardDrawing &drawing);
// The way to the position of a view, for GameSession::showShared()
MovePath pathOf(const core::Game &game, const room::SharedView &view);
// How many moves of its line showing the view adds to the game
int newMovesOf(const core::Game &game, const room::SharedView &view);
QList<DrawnShape> shapesOf(const std::vector<room::Mark> &marks);
