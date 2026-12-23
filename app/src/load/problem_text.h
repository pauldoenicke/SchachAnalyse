// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notation/pgn_reader.h"

#include <QString>

#include <vector>

// Explains a rejected position and what can be done about it.
QString fenProblemText(core::FenError error);

// Explains the first few problems of a PGN file with game and line, and tells how many more there are.
QString pgnProblemsText(const std::vector<core::PgnIssue> &issues);
