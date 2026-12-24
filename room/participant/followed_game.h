// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "room/protocol/message.h"
#include "room/rules/chess_clock.h"

#include <QString>

#include <array>
#include <optional>
#include <string>

namespace room {

// A game as one of the players sees it. Follows the host, but checks everything that can be checked on the board. A
// move of the own player shows at once and is taken back if the host refuses it.
class FollowedGame
{
public:
    // names by color. isResumed means that the app has forgotten the moves of its own player, because it was started
    // again. Otherwise the host cannot make moves for them.
    FollowedGame(int number, core::Color ownColor, const std::array<QString, 2> &names,
                 const std::optional<TimeControl> &control, bool isResumed);

    int number() const { return m_number; }
    core::Color ownColor() const { return m_ownColor; }
    // The played moves, with the names, the time control and the time left after every move. Includes a move that the
    // host has not confirmed yet. Complete with its result once end() is set.
    const core::Game &game() const { return m_shown ? *m_shown : m_confirmed; }
    const core::Game &confirmedGame() const { return m_confirmed; }
    std::optional<core::Color> drawOffer() const { return m_drawOffer; } // who offers
    const std::optional<GameEnd> &end() const { return m_end; }
    // Empty without a clock. Stands still for the own player as soon as the move is made.
    std::optional<ClockTimes> clock(milliseconds now) const;

    // Makes a move of the own player. Empty if it is not possible.
    std::optional<MakeMove> move(const core::Move &move, milliseconds now);
    void takeBack(int number);
    const std::optional<MakeMove> &unconfirmedMove() const { return m_unconfirmed; }

    // Returns false if the host tells something that cannot be true. Then only what was possible counts.
    bool follow(const GameState &state, milliseconds now);

private:
    bool followMoves(const GameState &state);
    bool isKnown(int number, const GameState &state) const;

    int m_number;
    core::Color m_ownColor;
    bool m_isResumed;
    core::Game m_confirmed;
    std::optional<ChessClock> m_clock;
    std::optional<core::Color> m_drawOffer;
    std::optional<GameEnd> m_end;

    std::optional<MakeMove> m_unconfirmed;
    std::optional<core::Game> m_shown; // with the unconfirmed move
    milliseconds m_movedAt{0};
};

} // namespace room
