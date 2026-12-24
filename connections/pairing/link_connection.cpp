// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/pairing/link_connection.h"

#include "room/protocol/json_format.h"

namespace connections {

LinkConnection::LinkConnection(Side side)
    : m_reader(side == Side::Host ? room::kLargestPlayerMessage : room::kLargestHostMessage)
{
}

void LinkConnection::use(Link *link)
{
    m_link = link;
    connect(link, &Link::received, this, &LinkConnection::receive);
}

void LinkConnection::lose()
{
    if (m_link)
        m_link->disconnect(this);
    m_link.clear();
    if (!std::exchange(m_isLost, true))
        emit lost();
}

void LinkConnection::send(const QByteArray &message)
{
    if (!m_link)
        return;
    const QList<QByteArray> chunks = splitMessage(message);
    for (const QByteArray &chunk : chunks)
        m_link->send(chunk);
}

void LinkConnection::receive(const QByteArray &chunk)
{
    if (!m_reader.add(chunk))
        lose();
    else if (const std::optional<QByteArray> message = m_reader.takeMessage())
        emit received(*message);
}

} // namespace connections
