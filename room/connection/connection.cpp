// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/connection/connection.h"

namespace room {

void discard(std::unique_ptr<Connection> connection)
{
    connection->disconnect();
    connection.release()->deleteLater();
}

} // namespace room
