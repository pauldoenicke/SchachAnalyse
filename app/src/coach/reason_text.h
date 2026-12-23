// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "coach/move_name.h"
#include "core/coach/reason.h"

#include <QString>

// One complete sentence about what a move does, or what is wrong with it.
// variant: chooses between equivalent sentences, any number from 0.
// previous: reason of the sentence before. If it is about the same piece, a pronoun replaces the name.
QString reasonText(const core::Reason &reason, int variant, const core::Reason *previous = nullptr,
                   MoveNaming name = moveName);
// Only who stands better after a quiet move, for a text that goes on with the next move
QString standingText(const core::Reason &plainMove, int variant, MoveNaming name = moveName);
