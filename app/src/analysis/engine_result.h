// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/move_class.h"
#include "core/game/game.h"
#include "engine/analysis.h"

// Connects the chess logic with the engine, which do not know each other.

// The moves since the last capture or pawn move are included, so that the engine recognizes repetitions.
Position enginePosition(const core::Game &game, core::Game::NodeId id);

core::Score toCore(const Score &score);

// Legal moves at the beginning of a variation, everything after the first illegal one is left out.
std::vector<core::Move> movesOf(const core::Position &position, const Variation &variation);

// Expects at least one variation.
core::Evaluation toEvaluation(const core::Position &position, const Analysis &analysis);

// For positions in which the game has ended, where the engine is not needed.
Analysis toAnalysis(const core::Evaluation &evaluation);
