// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/create_engine.h"

#include "engine/uci/uci_engine.h"
#include "engine/web/worker_channel.h"

QList<EngineVariant> engineVariants()
{
    return {{QStringLiteral("lite"), STOCKFISH_LITE_SIZE}, {QStringLiteral("full"), STOCKFISH_FULL_SIZE}};
}

std::unique_ptr<Engine> createEngine(const QString &variantId)
{
    UciSettings settings;
    // Stockfish reports 32 TB here too, but already fails at 3 GB.
    settings.maximumHashMb = 512;
    const QString id = chooseVariant(engineVariants(), variantId).id;
    return std::make_unique<UciEngine>(
        [id](QObject *parent) {
            return new WorkerChannel(QStringLiteral("stockfish/%1/stockfish.js").arg(id), parent);
        },
        settings);
}
