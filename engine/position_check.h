// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/analysis.h"

// Checks only the form of FEN and moves, so that no foreign text reaches the engine as a command.
// Whether the position is legal is up to the engine. Empty if there is no problem.
std::optional<QString> positionProblem(const Position &position);

bool isUciMove(const QString &move);
