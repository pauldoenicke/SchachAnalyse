// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/create_link.h"

#include "connections/webrtc/web/browser_link.h"

namespace connections {

std::unique_ptr<Link> createWebRtcLink(Side side, const WebRtcSettings &settings)
{
    return std::make_unique<BrowserLink>(side, settings);
}

} // namespace connections
