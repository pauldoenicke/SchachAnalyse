// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/live_clock.h"

#include "game/player.h"

#include <QCoreApplication>

#include <chrono>

using namespace std::chrono_literals;

LiveClock liveClock(room::milliseconds left, bool running)
{
    constexpr room::milliseconds kLow = 20s;
    constexpr room::milliseconds kTenths = 10s;
    LiveClock clock{.text = {}, .running = running, .low = left < kLow};
    if (left >= kTenths) {
        clock.text = clockText(std::chrono::ceil<std::chrono::seconds>(left));
        return clock;
    }
    const auto tenths = std::chrono::ceil<std::chrono::duration<qint64, std::deci>>(left).count();
    //: Seconds and tenths of a second on a clock
    clock.text = QCoreApplication::translate("LiveClock", "0:%1,%2").arg(tenths / 10, 2, 10, QChar(u'0')).arg(tenths % 10);
    return clock;
}
