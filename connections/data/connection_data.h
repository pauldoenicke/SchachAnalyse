// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/peer_description.h"

#include <variant>

// What a host and a guest have to tell each other once before they are connected, as compact bytes. How the bytes get
// to the other side is the task of an exchange, see exchange.h.
//
// Whoever can read or change them on the way can join instead of the guest. They contain addresses of both devices.
namespace connections {

// From the host
struct Offer
{
    QByteArray secret; // room::createSecret(), opens the door of the room
    PeerDescription peer;

    bool operator==(const Offer &) const = default;
};

// From the guest
struct Answer
{
    QByteArray offer; // offerId() of the offer that it belongs to
    PeerDescription peer;

    bool operator==(const Answer &) const = default;
};

enum class DataProblem {
    OtherVersion, // One of the two apps is too old.
    OfferInsteadOfAnswer,
    AnswerInsteadOfOffer,
    Invalid,
};

// The data have to be valid.
QByteArray writeOffer(const Offer &offer);
QByteArray writeAnswer(const Answer &answer);

// Strict: Whatever is incomplete, too long or out of range is invalid.
std::variant<Offer, DataProblem> readOffer(const QByteArray &bytes);
std::variant<Answer, DataProblem> readAnswer(const QByteArray &bytes);

// Short name of exactly this offer. Reveals nothing about it.
QByteArray offerId(const Offer &offer);

} // namespace connections
