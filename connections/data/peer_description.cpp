// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/data/peer_description.h"

#include <algorithm>

namespace connections {

namespace {

// "ice-char" of RFC 8839, 5.4. The limits for the length are smaller than there, but fit all known implementations.
bool isIceText(const QByteArray &text, qsizetype shortest, qsizetype longest)
{
    return text.size() >= shortest && text.size() <= longest && std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '/';
    });
}

bool isValid(const QHostAddress &address)
{
    if (address.isNull() || address.isMulticast() || address.isBroadcast() || !address.scopeId().isEmpty())
        return false;
    // The rest of 0.0.0.0/8 and of the IPv4 addresses written as IPv6 has several spellings and no use.
    if (address.protocol() == QAbstractSocket::IPv4Protocol)
        return address.toIPv4Address() >> 24 != 0;
    bool isIpv4 = false;
    address.toIPv4Address(&isIpv4);
    return address.protocol() == QAbstractSocket::IPv6Protocol && !isIpv4
        && address != QHostAddress(QHostAddress::AnyIPv6);
}

bool isValid(const QUuid &name)
{
    return !name.isNull();
}

} // namespace

bool isValid(const Candidate &candidate)
{
    return candidate.port != 0
        && std::visit([](const auto &address) { return isValid(address); }, candidate.address)
        // Only the own network knows such a name.
        && (candidate.kind == Candidate::Kind::Host || std::holds_alternative<QHostAddress>(candidate.address));
}

bool isValid(const PeerDescription &description)
{
    const QList<Candidate> &candidates = description.candidates;
    return isIceText(description.iceUser, 4, 32) && isIceText(description.icePassword, 22, 64)
        && description.fingerprint.size() == 32 && !candidates.isEmpty() && candidates.size() <= kMostCandidates
        && std::all_of(candidates.begin(), candidates.end(), [](const Candidate &c) { return isValid(c); });
}

} // namespace connections
