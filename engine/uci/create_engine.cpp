// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/create_engine.h"

#include "engine/uci/process_channel.h"
#include "engine/uci/stockfish_path.h"
#include "engine/uci/uci_engine.h"
#ifdef ENGINE_UPDATES
#include "engine/uci/installed_engines.h"
#endif

QList<EngineVariant> engineVariants()
{
    QList<EngineVariant> variants{{.id = QStringLiteral("bundled"), .version = QStringLiteral(STOCKFISH_VERSION)}};
#ifdef ENGINE_UPDATES
    for (const QString &version : installedEngineVersions())
        variants.append({.id = version, .version = version});
#endif
    return variants;
}

std::unique_ptr<Engine> createEngine(const QString &variantId)
{
    QString program = stockfishPath();
#ifdef ENGINE_UPDATES
    if (isEngineVersion(variantId))
        program = installedEngineProgram(variantId);
#else
    Q_UNUSED(variantId)
#endif
    return std::make_unique<UciEngine>([program](QObject *parent) {
        return new ProcessChannel(program, {}, parent);
    });
}
