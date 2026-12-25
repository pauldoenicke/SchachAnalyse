// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/presentation/presentation_state.h"
#include "room/presentation/shared_view.h"

#include <optional>

namespace room {

// A presentation as one of the two players sees it. Follows the state of the host, but a request of the own player
// shows at once and is taken back if the host has decided otherwise. Looking around freely is only known here.
class FollowedPresentation
{
public:
    enum class Role {
        None, // no presentation
        Leading,
        Following, // The board shows what the leader shows.
        LookingAround, // The leader goes on, but this board does not follow.
    };

    explicit FollowedPresentation(int ownSeat = 0) : m_seat(ownSeat) { }

    Role role() const;
    bool isActive() const { return m_state.active; }
    // The app whose analysis both see
    bool isSource() const { return m_state.active && m_state.source == m_seat; }
    // As the host has confirmed it, without own requests on their way
    const PresentationState &state() const { return m_state; }
    bool isLeaderConfirmed() const { return m_state.active && m_state.leader == m_seat; }
    // Whether the other player has ended the last one
    bool endedByOther() const { return !m_state.active && m_state.endedBy && *m_state.endedBy != m_seat; }
    // What the leader shows right now, also while looking around. Empty before the first view.
    const std::optional<SharedView> &leaderView() const { return m_view; }
    bool isOtherPaused() const { return m_otherPaused; }

    void setSeat(int seat) { m_seat = seat; }
    // Return the epoch to send with the request. Empty if the request makes no sense now.
    std::optional<int> takeControl();
    std::optional<int> handOver();
    void lookAround();
    void followAgain();

    // News from the host, already checked against the game
    void follow(const PresentationState &state);
    // A new connection: what was sent before may never have arrived, so only the host's next state counts.
    void dropRequest() { m_requested.reset(); }
    void show(const SharedView &view);
    void setOtherPaused(bool paused) { m_otherPaused = paused && m_state.active; }
    // The connection is gone for good.
    void forget();

private:
    int m_seat;
    PresentationState m_state;
    std::optional<int> m_requested; // epoch of an own request
    bool m_wantsToLead = false; // what that request asks for
    bool m_looksAround = false;
    std::optional<SharedView> m_view;
    bool m_otherPaused = false;
};

} // namespace room
