// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>

namespace connections {

struct PairingLimits
{
    // From the invitation to the answer. Players who pass on texts have to switch between two apps. Also how long both
    // sides wait for each other after a loss.
    std::chrono::milliseconds exchange = std::chrono::minutes(15);
    // After the answer, until the host gives up looking for a way
    std::chrono::milliseconds connecting = std::chrono::seconds(60);
    // After a loss, until the host looks again whether its device has a network
    std::chrono::milliseconds networkRetry = std::chrono::seconds(5);
};

} // namespace connections
