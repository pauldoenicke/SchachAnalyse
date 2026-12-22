// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/piece.h"
#include "core/rules/square.h"

#include <optional>

namespace core {

// When castling, the king moves two squares, for example e1 to g1.
struct Move
{
    Square from;
    Square to;
    std::optional<PieceType> promotion = std::nullopt;

    bool operator==(const Move &) const = default;
};

} // namespace core
