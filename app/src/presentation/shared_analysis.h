// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "engine/analysis.h"
#include "room/presentation/shared_evaluation.h"

#include <optional>

// Results of the engine as a presentation shares them. Whatever does not fit the limits of the protocol is cut off:
// later variations, the end of long ones, and moves that are not legal.

// Empty if the position cannot be shared or the analysis has no variation
std::optional<room::SharedEvaluation> sharedEvaluation(const core::Game &game, core::Game::NodeId node,
                                                       const Analysis &analysis, bool forGame);
Analysis analysisOf(const room::SharedEvaluation &evaluation);
