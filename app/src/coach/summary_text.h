// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "coach/move_name.h"
#include "core/coach/game_summary.h"

#include <QString>

// The key moment and the most frequent problem of each side, at most three sentences.
QString summaryText(const core::Game &game, const core::GameSummary &summary, MoveNaming name = moveName);
