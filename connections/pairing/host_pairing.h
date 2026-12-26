// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/exchange/exchange.h"
#include "connections/pairing/link.h"
#include "connections/pairing/pairing_limits.h"
#include "connections/pairing/pairing_problem.h"
#include "room/connection/connection.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <memory>

namespace connections {

class LinkConnection;

// Connects the app of the host with one guest, also again after the connection was lost.
//
// After a loss, two things happen at the same time: the link waits for the guest with the data that both already have,
// which is enough if at least the host can still be reached at its old address. And the exchange gets a new offer, in
// case that it is not.
class HostPairing : public QObject
{
    Q_OBJECT

public:
    // Takes connections that are open, for example RoomHost::add(). A new one never comes before the one before is lost
    // or deleted.
    using Arrival = std::function<void(std::unique_ptr<room::Connection>)>;

    // The secret comes from room::createSecret(). The exchange has to live longer than this object, and this object
    // longer than the receiver of the connections.
    HostPairing(std::unique_ptr<Link> link, HostExchange &exchange, const QByteArray &secret, Arrival arrival,
                const PairingLimits &limits = {}, QObject *parent = nullptr);
    ~HostPairing() override;

    // Makes an invitation for one guest. Call it again for a new one after failed(). An existing connection ends.
    void invite();
    // The app was stopped for a while and runs again. Looks for the other side at once.
    void wakeUp();

signals:
    // Everything has stopped, and nothing follows until the next invite(). A guest who was already connected can come
    // back for as long as an invitation is valid, so until then only Expired is reported.
    void failed(connections::PairingProblem problem);

private:
    void open();
    void waitForGuest();
    void listenAgain();
    void fail(PairingProblem problem);
    void stop();
    void dropConnection();

    const std::unique_ptr<Link> m_link;
    HostExchange &m_exchange;
    const QByteArray m_secret;
    const Arrival m_arrival;
    const PairingLimits m_limits;
    QTimer m_connecting;
    QTimer m_networkRetry;
    QTimer m_waiting; // for a guest who was already connected
    QPointer<LinkConnection> m_connection; // belongs to the receiver
};

} // namespace connections
