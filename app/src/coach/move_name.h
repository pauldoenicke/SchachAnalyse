// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/reason.h"

#include <QString>

#include <vector>

// With the piece letters of the display language, for example Sf3.
QString moveName(const core::MoveInPosition &move);

// The move and what follows, at most this many half-moves: Sf3 Sc6 Lb5
QString movesText(const core::MoveInPosition &first, const std::vector<core::Move> &continuation, std::size_t most);
