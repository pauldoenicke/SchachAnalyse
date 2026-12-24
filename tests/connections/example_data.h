// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/connection_data.h"

// Addresses for documentation, RFC 5737 and 3849
inline connections::PeerDescription examplePeer()
{
    using connections::Candidate;
    using Kind = Candidate::Kind;
    return {
        "4T9/",
        "dGhpcyBpcyBubyBzZWNyZXQ+",
        QByteArray::fromHex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"),
        {{Kind::Host, QHostAddress(QStringLiteral("192.168.178.20")), 50123},
         {Kind::Host, QHostAddress(QStringLiteral("2001:db8:1:2:3:4:5:6")), 50123},
         {Kind::Reflexive, QHostAddress(QStringLiteral("203.0.113.7")), 40001}},
    };
}

inline connections::Offer exampleOffer()
{
    return {"0123456789abcdef0123456789abcdef", examplePeer()};
}

inline connections::Answer exampleAnswer()
{
    return {connections::offerId(exampleOffer()), examplePeer()};
}
