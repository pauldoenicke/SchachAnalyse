// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/pairing/link.h"
#include "connections/pairing/pairing_limits.h"
#include "friend/room_way.h"

#include <functional>
#include <memory>

struct DirectRoomSettings
{
    std::function<std::unique_ptr<connections::Link>(connections::Side)> createLink;
    connections::PairingLimits limits = {};
};

// Two apps connect directly with each other. The players pass on two texts, and the app of the creator is the host.
RoomWays directRooms(const DirectRoomSettings &settings);

// With WebRTC and the STUN server that the user has chosen
RoomWays directRooms();
