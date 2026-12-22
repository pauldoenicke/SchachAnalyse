// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/process_channel.h"
#include "engine/uci/uci_engine.h"
#include "real_stockfish.h"

// For the browser variant Node.js runs the script, otherwise no argument is needed.
std::unique_ptr<Engine> createRealStockfish()
{
    const QStringList command{STOCKFISH_COMMAND};
    if (command.isEmpty())
        return nullptr;
    return std::make_unique<UciEngine>([command](QObject *parent) {
        return new ProcessChannel(command.constFirst(), command.sliced(1), parent);
    });
}
