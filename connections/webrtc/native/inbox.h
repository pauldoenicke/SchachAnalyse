// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>

#include <deque>
#include <functional>
#include <mutex>
#include <variant>

namespace connections {

// Brings everything that happens in the threads of libdatachannel to the thread of a QObject, in the same order. The
// callbacks of the library share it and may still run after the object is gone.
class Inbox
{
public:
    enum class State {
        Gathered, // knows all of its addresses
        Found, // a way to the other side, the handshake begins
        Opened,
        Closed, // also if this side is too slow for the other one
    };
    using Event = std::variant<State, QByteArray>;

    // onEvents is called in the thread of the receiver whenever there is something to take().
    Inbox(QObject *receiver, std::function<void()> onEvents);

    // ---- From any thread
    void add(Event event);

    // ---- From the thread of the receiver
    std::deque<Event> take();
    // Nothing is delivered any more. Has to be called before the receiver is destroyed.
    void close();

private:
    std::mutex m_mutex;
    QObject *m_receiver;
    const std::function<void()> m_onEvents;
    std::deque<Event> m_events;
    qsizetype m_size = 0; // of all messages
};

} // namespace connections
