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

// Two variations show whether the best move was the only good one. The classes of the moves need both.
constexpr int kGameVariations = 2;

EngineOptions defaultEngineOptions();
// What the user can choose on this kind of device. The engine may allow less, it then uses its own limit.
EngineLimits offeredLimits();

// The depth is what usually ends a search. The time only limits difficult positions and slow devices.
SearchSettings searchSettings(AnalysisLevel level);
