// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QString>

// Move in algebraic notation with the piece letters of the display language, plus !, ? and so on.
QString moveText(const core::Game &game, core::Game::NodeId id);

// Comment without embedded commands such as [%eval 0.3], which only programs understand.
QString commentText(const std::string &comment);
