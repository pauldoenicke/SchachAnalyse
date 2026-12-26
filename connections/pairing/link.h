// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/peer_description.h"
#include "connections/pairing/pairing_problem.h"

#include <QObject>

namespace connections {

enum class Side { Host, Guest };

// Way to one other app, as long as both know each other's description. Hides the library, so that everything around it
// works without it. It can be used again after a connection was lost.
//
// No signal is ever emitted from within a function of this interface.
class Link : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // Begins anew: describes this device and tries to reach the other side until close(). For the guest, setRemote()
    // has to come first, a host can also wait without it.
    virtual void start() = 0;
    // A newer description replaces the one before.
    virtual void setRemote(const PeerDescription &remote) = 0;
    // Only between opened() and closed(). Messages arrive complete and in order, or the link is closed. At most
    // kLargestLinkMessage bytes.
    virtual void send(const QByteArray &message) = 0;
    // What was sent just before still goes out if possible. No signal follows until the next start().
    virtual void close() = 0;
    // The app was stopped for a while, and its sockets may be gone without a word. Whatever still looks for the other
    // side begins again at once, with the same description. An open connection notices the loss itself.
    virtual void wakeUp() { }

signals:
    // Once after every start(), as soon as this side knows how it can be reached
    void described(const connections::PeerDescription &own);
    void opened();
    void received(const QByteArray &message);
    // The connection is gone for good. Attempts that fail before opened() are repeated without a signal.
    void closed();
    // There is no way at all to describe this device. Nothing follows until the next start().
    void failed(connections::PairingProblem problem);
};

// All known browsers can receive messages of this size.
inline constexpr qsizetype kLargestLinkMessage = 65536;

} // namespace connections
