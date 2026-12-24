// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/rules/game_end.h"

#include "core/rules/mating_material.h"
#include "room/rules/chess_clock.h"

namespace room {

int movesPlayed(const core::Game &game)
{
    return static_cast<int>(game.mainLine().size()) - 1;
}

bool haveBothMoved(const core::Game &game)
{
    return movesPlayed(game) >= 2;
}

const core::Position &lastPosition(const core::Game &game)
{
    return game.node(game.mainLine().back()).position;
}

std::optional<GameEnd> endOnBoard(const core::Game &game)
{
    switch (game.endingAt(game.mainLine().back())) {
    case core::Ending::None: break;
    case core::Ending::Checkmate: return GameEnd{EndReason::Checkmate, lastPosition(game).sideToMove()};
    case core::Ending::Stalemate: return GameEnd{EndReason::Stalemate};
    case core::Ending::InsufficientMaterial: return GameEnd{EndReason::InsufficientMaterial};
    case core::Ending::SeventyFiveMoves: return GameEnd{EndReason::SeventyFiveMoves};
    case core::Ending::FivefoldRepetition: return GameEnd{EndReason::FivefoldRepetition};
    }
    return std::nullopt;
}

std::optional<GameEnd> claimableDraw(const core::Game &game)
{
    const core::DrawClaims claims = game.drawClaimsAt(game.mainLine().back());
    if (claims.threefoldRepetition)
        return GameEnd{EndReason::ThreefoldRepetition};
    if (claims.fiftyMoves)
        return GameEnd{EndReason::FiftyMoves};
    return std::nullopt;
}

core::Result resultOf(const GameEnd &end, const core::Position &last)
{
    if (end.reason == EndReason::Aborted || (end.reason == EndReason::Abandoned && !end.loser))
        return core::Result::Open;
    if (!end.loser)
        return core::Result::Draw;
    const core::Color winner = otherColor(*end.loser);
    if ((end.reason == EndReason::Time || end.reason == EndReason::Abandoned)
        && !core::hasMatingMaterial(last, winner))
        return core::Result::Draw;
    return winner == core::Color::White ? core::Result::WhiteWins : core::Result::BlackWins;
}

bool isPossibleEnd(const std::optional<GameEnd> &end, const core::Game &game, bool hasClock)
{
    if (const std::optional<GameEnd> onBoard = endOnBoard(game))
        return end == onBoard;
    if (!end)
        return true;
    const core::DrawClaims claims = game.drawClaimsAt(game.mainLine().back());
    switch (end->reason) {
    case EndReason::Checkmate:
    case EndReason::Stalemate:
    case EndReason::InsufficientMaterial:
    case EndReason::SeventyFiveMoves:
    case EndReason::FivefoldRepetition:
        return false;
    case EndReason::FiftyMoves: return claims.fiftyMoves && !end->loser;
    case EndReason::ThreefoldRepetition: return claims.threefoldRepetition && !end->loser;
    case EndReason::DrawAgreement: return !end->loser;
    case EndReason::Resignation: return end->loser && haveBothMoved(game);
    case EndReason::Time:
        return hasClock && movesPlayed(game) > 0 && end->loser == lastPosition(game).sideToMove();
    case EndReason::Abandoned: return haveBothMoved(game);
    case EndReason::Aborted: return !end->loser && !haveBothMoved(game);
    }
    return false;
}

} // namespace room
