// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/create_engine.h"

#include <functional>

// Where the analysis gets its engine from. The tests replace it.
struct EngineProvider
{
    QList<EngineVariant> variants = engineVariants();
    std::function<std::unique_ptr<Engine>(const QString &variantId)> create = createEngine;
};
