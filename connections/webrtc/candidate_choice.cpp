// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/candidate_choice.h"

#include <QNetworkProxy>
#include <QUdpSocket>

#include <algorithm>

namespace connections {

namespace {

enum Group { LocalName, Ipv4, Ipv6, Groups };

// Two networks with IPv4 at the same time are common, for example cable and a VPN. A second IPv6 address is usually the
// permanent one, which would only make the device recognizable.
constexpr int kMost[Groups] = {2, 2, 1};

Group groupOf(const Candidate &candidate)
{
    const QHostAddress *ip = std::get_if<QHostAddress>(&candidate.address);
    if (!ip)
        return LocalName;
    return ip->protocol() == QAbstractSocket::IPv4Protocol ? Ipv4 : Ipv6;
}

} // namespace

QList<Candidate> chooseCandidates(const QList<Candidate> &all, const QList<QHostAddress> &preferred)
{
    QList<Candidate> candidates = all;
    const auto isPreferred = [&preferred](const Candidate &candidate) {
        const QHostAddress *ip = std::get_if<QHostAddress>(&candidate.address);
        return ip && preferred.contains(*ip);
    };
    std::stable_partition(candidates.begin(), candidates.end(), isPreferred);
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate &a, const Candidate &b) { return a.kind < b.kind; });

    QList<Candidate> chosen;
    int counts[3][Groups] = {};
    for (const Candidate &candidate : std::as_const(candidates)) {
        if (counts[int(candidate.kind)][groupOf(candidate)]++ < kMost[groupOf(candidate)])
            chosen.append(candidate);
    }
    return chosen.first(std::min<qsizetype>(chosen.size(), kMostCandidates));
}

QList<QHostAddress> preferredAddresses()
{
    QList<QHostAddress> addresses;
#ifndef Q_OS_WASM
    // Addresses for documentation, RFC 5737 and 3849. Connecting a UDP socket only chooses a route.
    for (const char *target : {"192.0.2.1", "2001:db8::1"}) {
        QUdpSocket socket;
        socket.setProxy(QNetworkProxy::NoProxy);
        socket.connectToHost(QHostAddress(QString::fromLatin1(target)), 9);
        if (!socket.localAddress().isNull())
            addresses.append(socket.localAddress());
    }
#endif
    return addresses;
}

} // namespace connections
