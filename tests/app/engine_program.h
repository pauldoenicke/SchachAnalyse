// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/engine_provider.h"
#include "engine/uci/process_channel.h"
#include "engine/uci/uci_engine.h"

#include <functional>

// An engine program instead of the bundled one. The arguments are asked for again at every start.
inline EngineProvider engineProgram(const QString &program, std::function<QStringList()> arguments = [] { return QStringList(); })
{
    return {.variants = {{QStringLiteral("bundled")}}, .create = [program, arguments](const QString &) {
        return std::make_unique<UciEngine>([program, arguments](QObject *parent) {
            return new ProcessChannel(program, arguments(), parent);
        });
    }};
}
