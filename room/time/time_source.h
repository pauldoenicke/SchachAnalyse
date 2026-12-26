// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>
#include <functional>
#include <memory>

namespace room {

using std::chrono::milliseconds;

// Calls its action once at a certain time or shortly after it, never from within setAt(). Deleting it stops it.
class Alarm
{
public:
    virtual ~Alarm() = default;
    // Replaces the time before. A time in the past means as soon as possible.
    virtual void setAt(milliseconds time) = 0;
};

// An alarm that is later than this means that the device or the app was asleep.
inline constexpr milliseconds kLateAlarm = std::chrono::seconds(2);

// Where the room gets the time from. The tests replace it, so that nobody has to wait.
class TimeSource
{
public:
    virtual ~TimeSource() = default;
    // Never goes back and does not depend on the clock that the user can set. Only differences have a meaning.
    virtual milliseconds now() const = 0;
    // The same, but without the time that the device was asleep, as far as the system can tell.
    virtual milliseconds awake() const { return now(); }
    virtual std::unique_ptr<Alarm> createAlarm(std::function<void()> action) = 0;
    // The app was stopped for a while and runs again, for example because the user has opened it. Alarms whose time has
    // passed act as soon as possible. Without this call they come later, because the system stops timers as well.
    virtual void wakeUp() { }
};

} // namespace room
