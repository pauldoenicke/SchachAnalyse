// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

namespace core {

// What a capture wins, in pawns, if both sides only take on the same square, always with the cheapest piece.
int exchangeGain(const Position &position, const Move &capture);

// Does this capture win material? It must pay off on the square itself when both sides take back there, and
// also if the opponent captures something else instead.
bool winsPiece(const Position &position, const Move &capture);

// Can the side to move win material by capturing on this square?
bool isLoose(const Position &position, Square square);

} // namespace core
