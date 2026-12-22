// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/engine_variant.h"

#include <algorithm>

EngineVariant chooseVariant(const QList<EngineVariant> &variants, const QString &id)
{
    const auto found = std::ranges::find(variants, id, &EngineVariant::id);
    return found != variants.end() ? *found : variants.constFirst();
}
