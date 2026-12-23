// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

// How thoroughly the engine searches each position.
enum class AnalysisLevel { Fast, Normal, Thorough };

struct SearchSettings
{
    SearchLimit limit;
    EngineOptions options;
};

// Two variations show whether the best move was the only good one. The classes of the moves need both.
constexpr int kGameVariations = 2;

// Until the user chooses another one. Phones and browsers would need minutes for more.
AnalysisLevel defaultLevel();

EngineOptions defaultEngineOptions();
// What the user can choose on this kind of device. The engine may allow less, it then uses its own limit.
EngineLimits offeredLimits();

// For the positions of a game, which decide about classes and accuracy. The settings are the same on every device
// and do not depend on what the user has chosen, so that the same game always gets the same result.
SearchSettings gameSearch(AnalysisLevel level);
// How many positions of a game can be searched at the same time with these threads and this memory. Each one
// needs its own engine.
int gameEngines(const EngineOptions &available);

// For all other positions on the board. As much as fits into a short time, which depends on the device.
SearchLimit boardLimit(AnalysisLevel level);
