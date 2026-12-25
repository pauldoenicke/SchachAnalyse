// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/presentation/followed_presentation.h"

namespace room {

FollowedPresentation::Role FollowedPresentation::role() const
{
    if (!m_state.active)
        return Role::None;
    const bool leads = m_requested ? m_wantsToLead : m_state.leader == m_seat;
    if (leads)
        return Role::Leading;
    return m_looksAround ? Role::LookingAround : Role::Following;
}

std::optional<TakeControl> FollowedPresentation::takeControl()
{
    if (role() == Role::None || role() == Role::Leading)
        return std::nullopt;
    m_requested = m_state.epoch;
    m_wantsToLead = true;
    m_looksAround = false;
    return TakeControl{m_state.epoch};
}

std::optional<HandOver> FollowedPresentation::handOver()
{
    if (role() != Role::Leading)
        return std::nullopt;
    m_requested = m_state.epoch;
    m_wantsToLead = false;
    m_looksAround = false;
    return HandOver{m_state.epoch};
}

void FollowedPresentation::lookAround()
{
    if (role() == Role::Following)
        m_looksAround = true;
}

void FollowedPresentation::followAgain()
{
    m_looksAround = false;
}

void FollowedPresentation::follow(const PresentationState &state)
{
    const bool leaderChanged = state.leader != m_state.leader || state.active != m_state.active;
    m_state = state;
    // The host answers a request either with a new epoch or, if it did not count, with a newer one that the request
    // did not know. A state of the same epoch was sent before the request arrived.
    if (!state.active || (m_requested && state.epoch != *m_requested))
        m_requested.reset();
    if (!state.active) {
        m_looksAround = false;
        m_view.reset();
        m_otherPaused = false;
    } else if (leaderChanged) {
        m_looksAround = false;
        // The new leader tells what it shows.
        m_view.reset();
    }
}

void FollowedPresentation::show(const SharedView &view)
{
    if (m_state.active && m_state.leader != m_seat)
        m_view = view;
}

void FollowedPresentation::forget()
{
    *this = FollowedPresentation(m_seat);
}

} // namespace room
