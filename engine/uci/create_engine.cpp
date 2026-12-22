// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/create_engine.h"

#include "engine/uci/process_channel.h"
#include "engine/uci/stockfish_path.h"
#include "engine/uci/uci_engine.h"

QList<EngineVariant> engineVariants()
{
    return {{QStringLiteral("bundled")}};
}

std::unique_ptr<Engine> createEngine(const QString &)
{
    return std::make_unique<UciEngine>([](QObject *parent) {
        return new ProcessChannel(stockfishPath(), {}, parent);
    });
}
