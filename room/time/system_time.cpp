// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/time/system_time.h"

#include <QTimer>

#include <algorithm>
#include <utility>

namespace room {

namespace {

class SystemAlarm : public Alarm
{
public:
    SystemAlarm(const TimeSource &time, std::function<void()> action) : m_time(time)
    {
        m_timer.setSingleShot(true);
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.callOnTimeout(std::move(action));
    }

    void setAt(milliseconds time) override { m_timer.start(std::max(time - m_time.now(), milliseconds(0))); }

private:
    const TimeSource &m_time;
    QTimer m_timer;
};

} // namespace

SystemTime::SystemTime()
{
    m_timer.start();
}

milliseconds SystemTime::now() const
{
    return milliseconds(m_timer.elapsed());
}

std::unique_ptr<Alarm> SystemTime::createAlarm(std::function<void()> action)
{
    return std::make_unique<SystemAlarm>(*this, std::move(action));
}

} // namespace room
