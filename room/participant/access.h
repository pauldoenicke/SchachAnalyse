// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

namespace room {

// What opens the door to a room. Secret, so it never belongs in a log.
struct Access
{
    QByteArray secret; // from the invitation
    QByteArray token = {}; // Leads back to the own seat. Empty before joining and after giving it up.
};

} // namespace room
