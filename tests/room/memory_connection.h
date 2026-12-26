// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/connection/connection.h"
#include "tests/room/simulated_time.h"

#include <QPointer>

#include <array>
#include <deque>

// Two connected ends in the same process, with a delay and with failures.
class MemoryLine : public std::enable_shared_from_this<MemoryLine>
{
    class End : public room::Connection
    {
    public:
        End(std::shared_ptr<MemoryLine> line, int side) : m_line(std::move(line)), m_side(side) { }
        ~End() override { m_line->closeFrom(m_side); }
        void send(const QByteArray &message) override { m_line->send(m_side, message); }

    private:
        std::shared_ptr<MemoryLine> m_line;
        int m_side;
    };

public:
    explicit MemoryLine(SimulatedTime &time, room::milliseconds delay = {}) : m_time(time), m_delay(delay) { }

    // Call once for side 0 and once for side 1.
    std::unique_ptr<room::Connection> createEnd(int side)
    {
        auto end = std::make_unique<End>(shared_from_this(), side);
        m_ends[side] = end.get();
        return end;
    }

    // Emits opened() at one side after the delay and then calls the action.
    void open(int side, std::function<void()> action)
    {
        m_time.later(m_delay, [line = shared_from_this(), side, action = std::move(action)] {
            if (line->m_isCut || !line->m_ends[side])
                return;
            emit line->m_ends[side]->opened();
            action();
        });
    }

    void setDelay(room::milliseconds delay) { m_delay = delay; }

    // Both sides lose the connection at once. Whatever is on its way is gone.
    void cut()
    {
        m_isCut = true;
        for (const QPointer<room::Connection> &end : m_ends)
            loseLater(end, {});
    }

    // Nothing arrives, and nobody notices. Afterwards everything arrives.
    void freeze() { m_isFrozen = true; }
    void thaw()
    {
        m_isFrozen = false;
        for (const int side : {0, 1}) {
            for (std::size_t i = 0; i < m_messages[side].size(); ++i)
                m_time.later({}, [line = shared_from_this(), side] { line->deliverNext(side); });
            if (m_isLeft[side])
                loseLater(m_ends[1 - side], {});
        }
    }

    // Last messages that were sent from side 0 and side 1
    std::array<QByteArrayList, 2> sent;

private:
    void send(int from, const QByteArray &message)
    {
        sent[from].append(message);
        if (m_isCut)
            return;
        m_messages[from].push_back(message);
        const room::milliseconds arrival = std::max(m_time.now() + m_delay, m_lastArrival[from]);
        m_lastArrival[from] = arrival;
        m_time.later(arrival - m_time.now(), [line = shared_from_this(), from] { line->deliverNext(from); });
    }

    void deliverNext(int from)
    {
        if (m_isCut || m_isFrozen || m_messages[from].empty())
            return;
        const QByteArray message = m_messages[from].front();
        m_messages[from].pop_front();
        if (const QPointer<room::Connection> &end = m_ends[1 - from])
            emit end->received(message);
    }

    void closeFrom(int side)
    {
        if (m_isFrozen) // Not even that arrives now.
            m_isLeft[side] = true;
        else if (!m_isCut)
            loseLater(m_ends[1 - side], std::max(m_delay, m_lastArrival[side] - m_time.now()));
    }

    void loseLater(const QPointer<room::Connection> &end, room::milliseconds delay)
    {
        m_time.later(delay, [end] {
            if (end)
                emit end->lost();
        });
    }

    SimulatedTime &m_time;
    room::milliseconds m_delay;
    bool m_isCut = false;
    bool m_isFrozen = false;
    std::array<bool, 2> m_isLeft{}; // while it was frozen
    std::array<QPointer<room::Connection>, 2> m_ends;
    std::array<std::deque<QByteArray>, 2> m_messages; // by sender
    std::array<room::milliseconds, 2> m_lastArrival{};
};
