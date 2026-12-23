// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

// How much time the user gives the engine for each position.
enum class AnalysisLevel { Fast, Normal, Thorough };

struct SearchSettings
{
    SearchLimit limit;
    EngineOptions options;
};

// The depth is what usually ends a search. The time only limits difficult positions and slow devices.
SearchSettings searchSettings(AnalysisLevel level);
