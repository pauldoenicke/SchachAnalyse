// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/pairing/link.h"
#include "connections/webrtc/web_rtc_settings.h"

#include <emscripten/val.h>

#include <string>

namespace connections {

// Link with the WebRTC of the browser. browser_link.js does the work, this class translates.
//
// In contrast to NativeLink, a web page cannot choose port and password. After a loss, the connection therefore always
// needs a new exchange.
class BrowserLink : public Link
{
    Q_OBJECT

public:
    BrowserLink(Side side, const WebRtcSettings &settings);
    ~BrowserLink() override;

    void start() override;
    void setRemote(const PeerDescription &remote) override;
    void send(const QByteArray &message) override;
    void close() override;

    // Called by the script
    void handleEvent(const std::string &event, const emscripten::val &data);

private:
    void describe(const std::string &sessionDescription);

    const Side m_side;
    emscripten::val m_link;
};

} // namespace connections
