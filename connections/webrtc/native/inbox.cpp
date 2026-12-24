// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/native/inbox.h"

#include <utility>

namespace connections {

namespace {

// Far more than a whole game. Whoever sends that much faster than it can be read means no good.
constexpr qsizetype kLargestSize = 4 * 1024 * 1024;
constexpr std::size_t kMostEvents = 10'000;

} // namespace

Inbox::Inbox(QObject *receiver, std::function<void()> onEvents)
    : m_receiver(receiver), m_onEvents(std::move(onEvents))
{
}

void Inbox::add(Event event)
{
    const std::lock_guard lock(m_mutex);
    if (!m_receiver || m_size > kLargestSize || m_events.size() > kMostEvents)
        return;
    if (const QByteArray *message = std::get_if<QByteArray>(&event))
        m_size += message->size();
    if (m_size > kLargestSize || m_events.size() == kMostEvents)
        event = State::Closed;
    m_events.push_back(std::move(event));
    if (m_events.size() == 1)
        QMetaObject::invokeMethod(m_receiver, m_onEvents, Qt::QueuedConnection);
}

std::deque<Inbox::Event> Inbox::take()
{
    const std::lock_guard lock(m_mutex);
    m_size = 0;
    return std::exchange(m_events, {});
}

void Inbox::close()
{
    const std::lock_guard lock(m_mutex);
    m_receiver = nullptr;
}

} // namespace connections
