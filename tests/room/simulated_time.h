// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <QCoreApplication>
#include <QEvent>

#include <map>
#include <set>
#include <utility>

// Time that only goes on when a test says so. Everything that is due happens in the right order.
class SimulatedTime : public room::TimeSource
{
public:
    using milliseconds = room::milliseconds;
    using EventId = std::pair<milliseconds, quint64>;

    // Connections close a little later than their owners are deleted.
    ~SimulatedTime() override { deleteDiscarded(); }

    milliseconds now() const override { return m_now; }
    milliseconds awake() const override { return m_now - m_slept; }

    std::unique_ptr<room::Alarm> createAlarm(std::function<void()> action) override
    {
        return std::make_unique<SimulatedAlarm>(*this, std::move(action));
    }

    EventId later(milliseconds delay, std::function<void()> action)
    {
        const EventId id{m_now + std::max(delay, milliseconds(0)), ++m_lastEvent};
        m_events.emplace(id, std::move(action));
        return id;
    }

    void advance(milliseconds duration)
    {
        const milliseconds end = m_now + duration;
        deleteDiscarded();
        while (!m_events.empty() && m_events.begin()->first.first <= end) {
            const auto event = m_events.extract(m_events.begin());
            m_now = std::max(m_now, event.key().first);
            event.mapped()();
            // Shows whoever still uses something that is already gone.
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        }
        m_now = std::max(m_now, end);
    }

    void wakeUp() override { ++wakeUps; }
    int wakeUps = 0;

    // The device sleeps: time goes on, but nothing happens until the next advance().
    void sleep(milliseconds duration)
    {
        m_now += duration;
        m_slept += duration;
    }

private:
    static void deleteDiscarded()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::sendPostedEvents(); // Only this makes Qt forget what is done, otherwise it gets slow.
    }

    class SimulatedAlarm : public room::Alarm
    {
    public:
        SimulatedAlarm(SimulatedTime &time, std::function<void()> action) : m_time(time), m_action(std::move(action))
        {
        }
        ~SimulatedAlarm() override { m_time.m_events.erase(m_event); }

        void setAt(milliseconds at) override
        {
            m_time.m_events.erase(m_event);
            m_event = m_time.later(at - m_time.now(), m_action);
        }

    private:
        SimulatedTime &m_time;
        std::function<void()> m_action;
        EventId m_event{};
    };

    milliseconds m_now{1'000'000}; // The start must not matter.
    milliseconds m_slept{0};
    quint64 m_lastEvent = 0;
    std::map<EventId, std::function<void()>> m_events;
};

// Time as one of several devices sees it. While it sleeps, its alarms wait, but the time goes on for all.
class Device : public room::TimeSource
{
public:
    explicit Device(SimulatedTime &time) : m_time(time) { }

    room::milliseconds now() const override { return m_time.now(); }

    std::unique_ptr<room::Alarm> createAlarm(std::function<void()> action) override
    {
        return std::make_unique<DeviceAlarm>(*this, std::move(action));
    }

    void fallAsleep() { m_isAsleep = true; }
    void wakeUp() override
    {
        m_isAsleep = false;
        for (DeviceAlarm *alarm : std::exchange(m_missed, {}))
            alarm->setAt(now());
    }

private:
    class DeviceAlarm : public room::Alarm
    {
    public:
        DeviceAlarm(Device &device, std::function<void()> action) : m_device(device), m_action(std::move(action))
        {
            m_alarm = device.m_time.createAlarm([this] {
                if (m_device.m_isAsleep)
                    m_device.m_missed.insert(this);
                else
                    m_action();
            });
        }
        ~DeviceAlarm() override { m_device.m_missed.erase(this); }

        void setAt(room::milliseconds time) override { m_alarm->setAt(time); }

    private:
        Device &m_device;
        std::function<void()> m_action;
        std::unique_ptr<room::Alarm> m_alarm;
    };

    SimulatedTime &m_time;
    bool m_isAsleep = false;
    std::set<DeviceAlarm *> m_missed;
};
