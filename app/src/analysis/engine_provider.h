// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/analysis_level.h"
#include "engine/create_engine.h"

#include <functional>

// Where the analysis gets its engines from, and what they may use. The tests replace it.
struct EngineProvider
{
    QList<EngineVariant> variants = engineVariants();
    std::function<std::unique_ptr<Engine>(const QString &variantId)> create = createEngine;
    EngineLimits limits = offeredLimits();
};
