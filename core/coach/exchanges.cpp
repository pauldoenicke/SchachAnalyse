// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/exchanges.h"

#include "core/coach/loose_piece.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>

namespace core {

namespace {

// Two pawns: enough for a principle that only holds with a clear surplus.
constexpr int kClearlyMoreMaterial = 2;

} // namespace

std::optional<Reason> findRecapture(const PlayedLine &line)
{
    if (!line.isRecapture())
        return std::nullopt;
    return Reason{.motif = Motif::Recapture, .player = line.player(), .pieces = {line.capturer(), *line.captured()},
                  .number = materialBalance(line.after(), line.player()),
                  .previousNumber = materialBalance(line.before(), line.player())};
}

std::optional<Reason> findTrade(const PlayedLine &line, Standing after)
{
    if (!line.captured() || line.captured()->piece.type == PieceType::Pawn || line.move().promotion
        || line.continuation().empty() || line.continuation().front().to != line.move().to
        || pieceValue(line.captured()->piece.type) != pieceValue(line.moved().piece.type))
        return std::nullopt;
    const bool ahead = after == Standing::Won && materialBalance(line.before(), line.player()) >= kClearlyMoreMaterial;
    return Reason{.motif = ahead ? Motif::SimplifyingTrade : Motif::Trade, .player = line.player(),
                  .pieces = {line.capturer(), *line.captured()}};
}

std::optional<Reason> findTradeOffer(const PlayedLine &line)
{
    const PlacedPiece moved = line.moved();
    if (moved.piece.type == PieceType::Pawn || moved.piece.type == PieceType::King || line.captured())
        return std::nullopt;
    for (const Move &reply : line.after().legalMoves()) {
        if (reply.to == moved.square && line.after().pieceAt(reply.from)->type == moved.piece.type
            && !attacks(line.before(), line.move().from, reply.from) && exchangeGain(line.after(), reply) == 0) {
            return Reason{.motif = Motif::TradeOffer, .player = line.player(),
                          .pieces = {moved, {{line.opponent(), moved.piece.type}, reply.from}}};
        }
    }
    return std::nullopt;
}

std::optional<Reason> findCapture(const PlayedLine &line)
{
    if (!line.captured())
        return std::nullopt;
    return Reason{.motif = Motif::Capture, .player = line.player(), .pieces = {line.capturer(), *line.captured()},
                  .number = materialBalance(line.after(), line.player()),
                  .previousNumber = materialBalance(line.before(), line.player())};
}

} // namespace core
