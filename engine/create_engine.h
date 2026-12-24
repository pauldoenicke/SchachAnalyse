// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"
#include "engine/engine_variant.h"

#include <memory>

// All variants available on this system. The first one is the default.
QList<EngineVariant> engineVariants();

// An unknown ID creates the default. A version that was removed in the meantime fails with ProgramMissing instead,
// so that the user finds out. To switch, delete the old engine and create a new one: nothing more arrives from the
// old one, and the new one numbers its searches from 1 again.
std::unique_ptr<Engine> createEngine(const QString &variantId = {});
