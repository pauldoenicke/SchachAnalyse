// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/presentation/presentation_state.h"

namespace room {

// The only valid state of a presentation, on the side of the host. It decides who leads, and so about requests that
// cross each other: a request only counts for the epoch that the player knew, so of two at the same time the first one
// wins and the second one is answered with the state that it did not know yet.
//
// Whether a presentation is allowed at all is the decision of RoomHost, which knows whether a game is running.
class PresentationRules
{
public:
    const PresentationState &state() const { return m_state; }
    bool isActive() const { return m_state.active; }
    bool mayShow(int seat) const { return m_state.active && seat == m_state.leader; }
    // forGame: results of the game, which only come from the source. All others come from the leader.
    bool mayShare(int seat, bool forGame) const
    {
        return m_state.active && seat == (forGame ? m_state.source : m_state.leader);
    }

    // All of these return whether the state has changed.
    bool start(int seat);
    bool takeControl(int seat, int epoch);
    bool handOver(int seat, int epoch);
    // By a player
    bool end(int seat);
    // Because a game begins or a player has left the room for good
    bool stop();
    // A player is back, leader and source have to tell everything again.
    bool welcome();

private:
    PresentationState m_state;
};

} // namespace room
