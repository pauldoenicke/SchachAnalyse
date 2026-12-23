// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/engine_provider.h"
#include "sources/game_source.h"

class QQmlApplicationEngine;

// Sets name, version and ID of the running application.
void setApplicationInfo();

void loadWindow(QQmlApplicationEngine &engine, const GameSourceSettings &sources = defaultGameSourceSettings(),
                const EngineProvider &engines = {});
