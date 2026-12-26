// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/time/system_time.h"

#include <QTimer>

#include <algorithm>
#include <optional>
#include <utility>

#if defined(Q_OS_LINUX) || defined(Q_OS_DARWIN)
#include <time.h>
#endif

namespace room {

class SystemAlarm : public Alarm
{
public:
    SystemAlarm(SystemTime &time, std::function<void()> action) : m_time(time)
    {
        m_timer.setSingleShot(true);
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.callOnTimeout([this, action = std::move(action)] {
            m_at.reset();
            action();
        });
        m_time.m_alarms.insert(this);
    }
    ~SystemAlarm() override { m_time.m_alarms.erase(this); }

    void setAt(milliseconds time) override
    {
        m_at = time;
        restart();
    }

    void restart()
    {
        if (m_at)
            m_timer.start(std::max(*m_at - m_time.now(), milliseconds(0)));
    }

private:
    SystemTime &m_time;
    QTimer m_timer;
    std::optional<milliseconds> m_at;
};

#if defined(Q_OS_LINUX) || defined(Q_OS_DARWIN)
static milliseconds read(clockid_t clock)
{
    timespec time{};
    clock_gettime(clock, &time);
    return std::chrono::duration_cast<milliseconds>(std::chrono::seconds(time.tv_sec) + std::chrono::nanoseconds(time.tv_nsec));
}
#endif

milliseconds SystemTime::now() const
{
    // The usual clock for differences stands still during sleep on Linux and Android, and on macOS and iOS.
#if defined(Q_OS_LINUX)
    return read(CLOCK_BOOTTIME);
#elif defined(Q_OS_DARWIN)
    return read(CLOCK_MONOTONIC);
#else
    return std::chrono::duration_cast<milliseconds>(std::chrono::steady_clock::now().time_since_epoch());
#endif
}

milliseconds SystemTime::awake() const
{
#if defined(Q_OS_LINUX)
    return read(CLOCK_MONOTONIC);
#elif defined(Q_OS_DARWIN)
    return read(CLOCK_UPTIME_RAW);
#else
    return now(); // Windows has no such clock in the standard library.
#endif
}

std::unique_ptr<Alarm> SystemTime::createAlarm(std::function<void()> action)
{
    return std::make_unique<SystemAlarm>(*this, std::move(action));
}

void SystemTime::wakeUp()
{
    for (SystemAlarm *alarm : m_alarms)
        alarm->restart();
}

} // namespace room
