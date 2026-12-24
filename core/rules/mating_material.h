// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

namespace core {

// Could this side still checkmate with the help of the worst possible replies (FIDE 6.9)? Decides whether a player
// who runs out of time loses. By material only, so blocked positions count as winnable.
bool hasMatingMaterial(const Position &position, Color color);

} // namespace core
