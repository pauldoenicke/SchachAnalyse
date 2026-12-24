// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

namespace connections {

// Identity of one side during a pairing. libdatachannel can create one itself, but only for a single attempt.
struct Certificate
{
    std::string certificate; // PEM
    std::string key;
};

// Signed by itself: the fingerprint in the PeerDescription vouches for it. Empty if the system has no random numbers.
Certificate createCertificate();

} // namespace connections
