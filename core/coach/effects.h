// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/played_line.h"
#include "core/coach/reason.h"
#include "core/evaluation/score.h"

#include <map>

namespace core {

struct Outlook
{
    Score score; // after the move
    bool sound; // Good enough that material left behind counts as a sacrifice and not as a mistake.
};

// The most important first
using Effects = std::multimap<Motif, Reason>;

// Everything a move does that the position and the line prove. Never empty.
Effects effectsOf(const PlayedLine &line, const Outlook &outlook);

// Do both say nearly the same?
bool overlap(const Reason &first, const Reason &second);

// Mate or a draw on the board
bool endsGame(Motif motif);

// Only worth mentioning if there is nothing else to say
bool saysLittle(Motif motif);

// Mate, material or an immediate draw, so more than a good place for a piece.
bool isDecisive(Motif motif);

} // namespace core
