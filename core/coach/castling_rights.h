// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

namespace core {

// May this side still castle at all, now or later?
bool mayCastle(const Position &position, Color color);

} // namespace core
