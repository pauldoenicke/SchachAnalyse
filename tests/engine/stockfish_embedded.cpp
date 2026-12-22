// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/embedded/embedded_engine.h"
#include "real_stockfish.h"

std::unique_ptr<Engine> createRealStockfish()
{
    return std::make_unique<EmbeddedEngine>(QStringLiteral(STOCKFISH_NET_FILE));
}
