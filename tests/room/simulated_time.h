// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <QCoreApplication>
#include <QEvent>

#include <map>
#include <utility>

// Time that only goes on when a test says so. Everything that is due happens in the right order.
class SimulatedTime : public room::TimeSource
{
public:
    using milliseconds = room::milliseconds;
    using EventId = std::pair<milliseconds, quint64>;

    milliseconds now() const override { return m_now; }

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
        while (!m_events.empty() && m_events.begin()->first.first <= end) {
            const auto event = m_events.extract(m_events.begin());
            m_now = std::max(m_now, event.key().first);
            event.mapped()();
            // Shows whoever still uses something that is already gone.
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        }
        m_now = std::max(m_now, end);
    }

    // The device sleeps: time goes on, but nothing happens until the next advance().
    void sleep(milliseconds duration) { m_now += duration; }

private:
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
    quint64 m_lastEvent = 0;
    std::map<EventId, std::function<void()>> m_events;
};
