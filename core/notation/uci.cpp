// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/uci.h"

namespace core {

std::optional<Move> readUci(const Position &position, std::string_view text)
{
    for (const Move &move : position.legalMoves()) {
        if (writeUci(move) == text)
            return move;
    }
    return std::nullopt;
}

std::string writeUci(const Move &move)
{
    std::string text;
    for (const Square square : {move.from, move.to}) {
        text += static_cast<char>('a' + square.file());
        text += static_cast<char>('1' + square.rank());
    }
    if (move.promotion)
        text += "pnbrqk"[static_cast<int>(*move.promotion)];
    return text;
}

} // namespace core
