// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <set>

namespace room {

class SystemAlarm;

// Real time, needs an event loop. Has to live longer than its alarms. It goes on while the device sleeps, because it
// does so for the other player.
class SystemTime : public TimeSource
{
public:
    milliseconds now() const override;
    milliseconds awake() const override;
    std::unique_ptr<Alarm> createAlarm(std::function<void()> action) override;
    void wakeUp() override;

private:
    friend class SystemAlarm;

    std::set<SystemAlarm *> m_alarms;
};

} // namespace room
