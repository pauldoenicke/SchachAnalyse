// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/loose_piece.h"

#include "core/evaluation/sacrifice.h"

#include <algorithm>

namespace core {

int exchangeGain(const Position &position, const Move &capture)
{
    const std::optional<Piece> captured = position.pieceAt(capture.to);
    if (!captured)
        return 0;
    const Position after = *position.after(capture);
    std::optional<Move> cheapest;
    for (const Move &reply : after.legalMoves()) {
        if (reply.to == capture.to
            && (!cheapest || pieceValue(after.pieceAt(reply.from)->type) < pieceValue(after.pieceAt(cheapest->from)->type)))
            cheapest = reply;
    }
    // Nobody has to take back.
    return pieceValue(captured->type) - (cheapest ? std::max(0, exchangeGain(after, *cheapest)) : 0);
}

bool winsPiece(const Position &position, const Move &capture)
{
    return exchangeGain(position, capture) > 0 && materialGain(position, capture) > 0;
}

bool isLoose(const Position &position, Square square)
{
    return position.pieceAt(square) && std::ranges::any_of(position.legalMoves(), [&](const Move &move) {
        return move.to == square && winsPiece(position, move);
    });
}

} // namespace core
