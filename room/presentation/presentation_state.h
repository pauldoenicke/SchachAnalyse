// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>

namespace room {

// Who leads, as the host decides it. The host sends it after every change to both, and as the answer to a request
// that does not count to the one who has sent it.
struct PresentationState
{
    bool active = false;
    int leader = 0; // seat
    int source = 0; // seat of the app whose analysis both see
    int epoch = 0; // grows with every change of the leader
    // Grows whenever a player comes back. Leader and source then send their state again.
    int audience = 0;
    std::optional<int> endedBy = std::nullopt; // seat, after the end of the last presentation

    bool operator==(const PresentationState &) const = default;
};

} // namespace room
