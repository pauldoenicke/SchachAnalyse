// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/connection/connection.h"

namespace room {

void discard(std::unique_ptr<Connection> connection)
{
    // Not all signals: whoever has made the connection has to notice that it is destroyed, otherwise it takes the link
    // for open and never makes another one.
    for (const auto signal : {&Connection::opened, &Connection::lost})
        QObject::disconnect(connection.get(), signal, nullptr, nullptr);
    QObject::disconnect(connection.get(), &Connection::received, nullptr, nullptr);
    connection.release()->deleteLater();
}

} // namespace room
