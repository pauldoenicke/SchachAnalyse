// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/session_description.h"

#include <optional>

namespace connections {

namespace {

// RFC 8445, 5.1.2.1. The order of the candidates decides between those of the same kind.
quint32 priority(const Candidate &candidate, int position)
{
    constexpr quint32 kPreferences[] = {126, 100, 0};
    return kPreferences[int(candidate.kind)] << 24 | quint32(65535 - position) << 8 | 255;
}

QByteArray writeCandidate(const Candidate &candidate, int position)
{
    QByteArray address;
    if (const QHostAddress *ip = std::get_if<QHostAddress>(&candidate.address))
        address = ip->toString().toLatin1();
    else
        address = std::get<QUuid>(candidate.address).toByteArray(QUuid::WithoutBraces) + ".local";
    const QByteArray number = QByteArray::number(position + 1);
    QByteArray line = "a=candidate:" + number + " 1 UDP " + QByteArray::number(priority(candidate, position)) + ' '
        + address + ' ' + QByteArray::number(candidate.port) + " typ ";
    // The address of the device behind it is of no use to anybody, but has to be there.
    switch (candidate.kind) {
    case Candidate::Kind::Host: return line + "host";
    case Candidate::Kind::Reflexive: return line + "srflx raddr 0.0.0.0 rport 0";
    case Candidate::Kind::Relayed: return line + "relay raddr 0.0.0.0 rport 0";
    }
    return line;
}

// "foundation component transport priority address port typ type ...", RFC 8839, 5.1
std::optional<Candidate> readCandidate(const QByteArray &text)
{
    const QList<QByteArray> fields = text.simplified().split(' ');
    if (fields.size() < 8 || fields[1] != "1" || fields[2].toLower() != "udp" || fields[6] != "typ")
        return std::nullopt;
    Candidate candidate;
    candidate.port = fields[5].toUShort();
    if (fields[7] == "srflx")
        candidate.kind = Candidate::Kind::Reflexive;
    else if (fields[7] == "relay")
        candidate.kind = Candidate::Kind::Relayed;
    else if (fields[7] != "host")
        return std::nullopt;
    if (fields[4].endsWith(".local"))
        candidate.address = QUuid::fromString(QLatin1StringView(fields[4].chopped(6)));
    else
        candidate.address = QHostAddress(QString::fromLatin1(fields[4]));
    return isValid(candidate) ? std::optional(candidate) : std::nullopt;
}

} // namespace

QByteArray writeSessionDescription(const PeerDescription &peer, Side side)
{
    QByteArrayList lines = {
        "v=0",
        "o=- 1 1 IN IP4 0.0.0.0",
        "s=-",
        "t=0 0",
        "a=group:BUNDLE 0",
        "m=application 9 UDP/DTLS/SCTP webrtc-datachannel",
        "c=IN IP4 0.0.0.0",
        "a=mid:0",
        "a=sendrecv",
        "a=ice-ufrag:" + peer.iceUser,
        "a=ice-pwd:" + peer.icePassword,
        "a=fingerprint:sha-256 " + peer.fingerprint.toHex(':').toUpper(),
        side == Side::Host ? "a=setup:actpass" : "a=setup:active",
        "a=sctp-port:5000",
        "a=max-message-size:" + QByteArray::number(kLargestLinkMessage),
    };
    for (int i = 0; i < peer.candidates.size(); ++i)
        lines.append(writeCandidate(peer.candidates[i], i));
    lines.append("a=end-of-candidates");
    return lines.join("\r\n") + "\r\n";
}

PeerDescription readSessionDescription(const QByteArray &text)
{
    PeerDescription peer;
    const QByteArrayList lines = text.split('\n');
    for (const QByteArray &line : lines) {
        const qsizetype colon = line.indexOf(':');
        const QByteArray name = line.first(std::max<qsizetype>(colon, 0));
        const QByteArray value = line.sliced(colon + 1).trimmed();
        if (name == "a=ice-ufrag") {
            peer.iceUser = value;
        } else if (name == "a=ice-pwd") {
            peer.icePassword = value;
        } else if (name == "a=fingerprint" && value.toLower().startsWith("sha-256 ")) {
            peer.fingerprint = QByteArray::fromHex(value.sliced(8));
        } else if (name == "a=candidate") {
            const std::optional<Candidate> candidate = readCandidate(value);
            if (candidate && !peer.candidates.contains(*candidate))
                peer.candidates.append(*candidate);
        }
    }
    return peer;
}

} // namespace connections
