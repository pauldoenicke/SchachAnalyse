// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/peer_description.h"
#include "connections/pairing/link.h"

#include <QByteArray>

// Session descriptions (SDP, RFC 8866) are what WebRTC works with. They are long and full of things that never change
// for a single data channel. The other side therefore only sends a PeerDescription, and its session description is
// written here. That way, no text of a stranger ever reaches the library.
namespace connections {

// The data channel has this fixed number, so that neither side has to announce it.
inline constexpr int kDataChannelId = 0;

// The host makes the offer, the guest the answer. The description has to be valid.
QByteArray writeSessionDescription(const PeerDescription &peer, Side side);

// From the own library or browser. Leaves out candidates that are of no use. Whatever is missing stays empty.
PeerDescription readSessionDescription(const QByteArray &text);

} // namespace connections
