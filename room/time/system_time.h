// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <QElapsedTimer>

namespace room {

// Real time, needs an event loop. Has to live longer than its alarms.
class SystemTime : public TimeSource
{
public:
    SystemTime();
    milliseconds now() const override;
    std::unique_ptr<Alarm> createAlarm(std::function<void()> action) override;

private:
    QElapsedTimer m_timer;
};

} // namespace room
