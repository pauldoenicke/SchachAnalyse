// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/rules/chess_clock.h"

#include <algorithm>

namespace room {

namespace {

constexpr std::size_t indexOf(core::Color color)
{
    return static_cast<std::size_t>(color);
}

} // namespace

ChessClock::ChessClock(const ClockTimes &left) : m_left(left) { }

void ChessClock::start(core::Color color, milliseconds now)
{
    stop(now);
    m_running = color;
    m_startedAt = now;
}

void ChessClock::stop(milliseconds now)
{
    m_left = left(now);
    m_running.reset();
}

void ChessClock::add(core::Color color, milliseconds time)
{
    m_left[indexOf(color)] += time;
}

milliseconds ChessClock::left(core::Color color, milliseconds now) const
{
    const milliseconds left = m_left[indexOf(color)];
    return m_running == color ? std::max(left - (now - m_startedAt), milliseconds(0)) : left;
}

ClockTimes ChessClock::left(milliseconds now) const
{
    return {left(core::Color::White, now), left(core::Color::Black, now)};
}

std::optional<milliseconds> ChessClock::deadline() const
{
    if (!m_running)
        return std::nullopt;
    return m_startedAt + m_left[indexOf(*m_running)];
}

} // namespace room
