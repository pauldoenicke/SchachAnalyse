// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/peer_description.h"

namespace connections {

// The addresses that the other side gets to know, the best ones first. Only as many as are useful: a device with
// virtual networks can have dozens, and every one of them tells something about it.
//
// preferred are the addresses that the system uses for the internet. A router lets answers through to exactly these.
QList<Candidate> chooseCandidates(const QList<Candidate> &all, const QList<QHostAddress> &preferred);

// Asks the system, without sending anything.
QList<QHostAddress> preferredAddresses();

} // namespace connections
