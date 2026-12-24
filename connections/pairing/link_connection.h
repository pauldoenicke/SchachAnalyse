// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/pairing/link.h"
#include "connections/pairing/message_chunks.h"
#include "room/connection/connection.h"

#include <QPointer>

namespace connections {

// What the room gets to see of a link: one connection, from its beginning until it is lost. The guest already receives
// it while the link still looks for a way. Whoever owns the link closes it once this object is destroyed.
class LinkConnection : public room::Connection
{
    Q_OBJECT

public:
    explicit LinkConnection(Side side);

    // The link has just been opened.
    void use(Link *link);
    // Nothing will come any more. Emits lost(), unless that has already happened.
    void lose();

    void send(const QByteArray &message) override;

private:
    void receive(const QByteArray &chunk);

    QPointer<Link> m_link;
    MessageReader m_reader;
    bool m_isLost = false;
};

} // namespace connections
