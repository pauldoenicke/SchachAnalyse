// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "room/rules/chess_clock.h"
#include "room/rules/game_end.h"
#include "room/rules/time_control.h"

#include <optional>
#include <string_view>

namespace room {

// One running game with all rules: moves, clock, offers and the end. Knows neither players nor connections. Before
// anything else happens, every function checks whether time is up, so a move that arrives at zero is too late.
class LiveGame
{
public:
    explicit LiveGame(const std::optional<TimeControl> &control);

    const core::Game &game() const { return m_game; }
    const std::optional<ChessClock> &clock() const { return m_clock; }
    std::optional<core::Color> drawOffer() const { return m_drawOffer; } // who offers
    const std::optional<GameEnd> &end() const { return m_end; }
    // When time will be up. Empty if no clock is running.
    std::optional<milliseconds> deadline() const;

    // moveNumber counts half-moves from 0, so that a late move is never taken for another one. False if refused.
    // The clocks start with the first move of White. A move declines an offer of the opponent.
    bool play(core::Color color, int moveNumber, std::string_view uci, milliseconds now);
    // Both end the game without a result as long as not both have made a move.
    void resign(core::Color color, milliseconds now);
    // Without a loser, it is nobody's fault or that of both.
    void abandon(const std::optional<core::Color> &loser, milliseconds now);
    // Offers a draw, or accepts the offer of the opponent.
    void agreeToDraw(core::Color color, milliseconds now);
    void declineDraw(core::Color color, milliseconds now);
    void claimDraw(core::Color color, milliseconds now);
    // Ends the game if time is up.
    void checkTime(milliseconds now);

private:
    bool isRunning(milliseconds now);
    void giveUp(const GameEnd &end, milliseconds now);
    void finish(const GameEnd &end, milliseconds now);

    core::Game m_game;
    std::optional<TimeControl> m_control;
    std::optional<ChessClock> m_clock;
    std::optional<core::Color> m_drawOffer;
    std::optional<GameEnd> m_end;
};

} // namespace room
