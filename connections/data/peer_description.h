// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QList>
#include <QUuid>

#include <variant>

// What one app has to know about the other one to connect directly.
namespace connections {

// An address where an app may be reachable
struct Candidate
{
    enum class Kind {
        Host, // of the device itself, in its own network
        Reflexive, // of the router, as a STUN server has seen it
        Relayed, // of a TURN server. Not used yet, but part of the format.
    };

    Kind kind = Kind::Host;
    // Browsers hide the addresses of the device behind a random name "<uuid>.local", which only its own network knows.
    std::variant<QHostAddress, QUuid> address;
    quint16 port = 0;

    bool operator==(const Candidate &) const = default;
};

struct PeerDescription
{
    // Password for the search for a way. It proves nothing about the encryption.
    QByteArray iceUser;
    QByteArray icePassword;
    QByteArray fingerprint; // SHA-256 of the certificate, 32 bytes. The connection is refused if it differs.
    QList<Candidate> candidates; // The best ones come first.

    bool operator==(const PeerDescription &) const = default;
};

inline constexpr int kMostCandidates = 8;

// Whether everything has the right form, so that it cannot smuggle anything into a session description.
bool isValid(const Candidate &candidate);
bool isValid(const PeerDescription &description);

} // namespace connections
