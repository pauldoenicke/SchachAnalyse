// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/presentation/presentation_rules.h"

namespace room {

bool PresentationRules::start(int seat)
{
    if (m_state.active)
        return false; // The other player was faster and leads.
    m_state.active = true;
    m_state.leader = seat;
    m_state.source = seat;
    ++m_state.epoch;
    m_state.endedBy.reset();
    return true;
}

bool PresentationRules::takeControl(int seat, int epoch)
{
    if (!m_state.active || epoch != m_state.epoch || seat == m_state.leader)
        return false;
    m_state.leader = seat;
    ++m_state.epoch;
    return true;
}

bool PresentationRules::handOver(int seat, int epoch)
{
    if (!m_state.active || epoch != m_state.epoch || seat != m_state.leader)
        return false;
    m_state.leader = 1 - seat;
    ++m_state.epoch;
    return true;
}

bool PresentationRules::end(int seat)
{
    if (!m_state.active)
        return false;
    m_state.active = false;
    m_state.endedBy = seat;
    ++m_state.epoch;
    return true;
}

bool PresentationRules::stop()
{
    if (!m_state.active)
        return false;
    m_state.active = false;
    m_state.endedBy.reset();
    ++m_state.epoch;
    return true;
}

bool PresentationRules::welcome()
{
    if (!m_state.active)
        return false;
    ++m_state.audience;
    return true;
}

} // namespace room
