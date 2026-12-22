// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notation/pgn_reader.h"

#include <QString>

// Explains a rejected position and what can be done about it.
QString fenProblemText(core::FenError error);

// Explains one problem of a PGN file, with game and line.
QString pgnProblemText(const core::PgnIssue &issue);
