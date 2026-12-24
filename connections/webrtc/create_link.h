// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/pairing/link.h"
#include "connections/webrtc/web_rtc_settings.h"

#include <memory>

namespace connections {

// A data channel of WebRTC: with libdatachannel in the apps, with the built-in WebRTC in the browser. Both understand
// each other.
std::unique_ptr<Link> createWebRtcLink(Side side, const WebRtcSettings &settings = {});

} // namespace connections
