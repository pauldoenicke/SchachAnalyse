// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace connections {

// Why two apps did not get connected. The user interface translates it.
enum class PairingProblem {
    Expired, // Nobody has answered the invitation in time.
    NoNetwork, // This device has no address at all.
    // Both apps know each other, but no way leads from one to the other, for example because of a strict router or
    // firewall. For the guest it can also mean that the host has never received the answer.
    NoDirectWay,
};

} // namespace connections
