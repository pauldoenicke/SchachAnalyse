// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

#include <memory>

// Real Stockfish for tst_stockfish.cpp, one file per implementation. Null if built without it.
std::unique_ptr<Engine> createRealStockfish();
