// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/connection_data.h"
#include "connections/pairing/pairing_problem.h"

#include <QObject>

#include <chrono>

// How the data for a connection get from one app to the other. The players can pass them on as text, see
// text/text_exchange.h, or a server between the two apps can do it without them.
//
// - Everything takes its time, and signals are never emitted from within publish(), fetch() or reply().
// - Offer and answer have to stay secret and unchanged on the way.
// - After a connection was lost, all of it happens again with new data. If nobody has to help, the players do not
//   notice anything of it.
namespace connections {

class HostExchange : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // Makes the offer available for one guest and waits for the answer to it, but not longer than the limit. Replaces
    // the offer before.
    virtual void publish(const Offer &offer, std::chrono::milliseconds limit) = 0;
    // The offer is not needed any more, for example because the guest is back. No signal follows.
    virtual void cancel() = 0;

signals:
    // At most once for every offer, and only with an answer to the last one
    void answered(const connections::Answer &answer);
    // Nothing follows until the next publish().
    void failed(connections::PairingProblem problem);
};

class GuestExchange : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // Waits for an offer of the host. It may also come later, for example once the host has noticed the loss. With a
    // secret, only offers of this room count.
    virtual void fetch(const QByteArray &secret) = 0;
    // To the last offer
    virtual void reply(const Answer &answer) = 0;
    // No signal follows until the next fetch().
    virtual void cancel() = 0;

signals:
    // A second offer replaces the first one, but always comes from the same room.
    void offered(const connections::Offer &offer);
    void failed(connections::PairingProblem problem);
};

} // namespace connections
