// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <chrono>

namespace connections {

struct WebRtcSettings
{
    // Tells an app the address under which the internet sees it. It learns this address, but nothing about the room.
    // Without it, only connections within the same network and with IPv6 are possible.
    // docs/architecture.md compares public servers.
    QString stunHost = QStringLiteral("stun.cloudflare.com");
    quint16 stunPort = 3478;
    // The description is finished after this time, even if the STUN server has not answered.
    std::chrono::milliseconds gathering = std::chrono::seconds(5);
    // How long both sides may take to agree on the encryption, once they have found each other. If one of them has
    // disappeared meanwhile and comes back, the library would keep it waiting for a minute.
    std::chrono::milliseconds handshake = std::chrono::seconds(10);
    // Only for tests: uses nothing but this address of the device. Not possible in the browser.
    QString onlyAddress = {};
};

} // namespace connections
