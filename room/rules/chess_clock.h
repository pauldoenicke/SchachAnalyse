// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/piece.h"
#include "room/time/time_source.h"

#include <array>
#include <optional>

namespace room {

constexpr core::Color otherColor(core::Color color)
{
    return color == core::Color::White ? core::Color::Black : core::Color::White;
}

using ClockTimes = std::array<milliseconds, 2>; // by core::Color

// Both clocks of a game. At most one of them is running. Does not know the time itself.
class ChessClock
{
public:
    explicit ChessClock(const ClockTimes &left);

    void start(core::Color color, milliseconds now); // stops the other one
    void stop(milliseconds now);
    void add(core::Color color, milliseconds time);

    milliseconds left(core::Color color, milliseconds now) const; // never negative
    ClockTimes left(milliseconds now) const;
    // When the running clock is at zero. Empty if none is running.
    std::optional<milliseconds> deadline() const;

private:
    ClockTimes m_left;
    std::optional<core::Color> m_running;
    milliseconds m_startedAt{0};
};

} // namespace room
