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

#include <memory>

namespace connections {

class LinkConnection;

// Connects the app of a guest with a host, also again after the connection was lost. See HostPairing.
class GuestPairing : public QObject
{
    Q_OBJECT

public:
    // The exchange has to live longer than this object, and this object longer than whoever calls dial().
    GuestPairing(std::unique_ptr<Link> link, GuestExchange &exchange, const PairingLimits &limits = {},
                 QObject *parent = nullptr);
    ~GuestPairing() override;

    // Waits for the first offer. From then on, this object belongs to one room and ignores offers of any other,
    // because the player would lose the seat and tell a stranger the secrets of the room. Whoever comes back to a room
    // after a restart of the app gives its secret.
    void start(const QByteArray &secret = {});
    // For room::Dial, after invited(). Opens as soon as there is a way to the host. Every further call after a loss
    // tries again with the known data and also accepts new ones.
    std::unique_ptr<room::Connection> dial();
    // The app was stopped for a while and runs again. Looks for the other side at once.
    void wakeUp();

signals:
    // There is an invitation. The secret opens the door of its room.
    void invited(const QByteArray &secret);
    // Says why the connection from dial() is lost afterwards. dial() or start() begin again.
    void failed(connections::PairingProblem problem);

private:
    void open();
    void stop();
    void fail(PairingProblem problem);
    void loseConnection();

    const std::unique_ptr<Link> m_link;
    GuestExchange &m_exchange;
    const PairingLimits m_limits;
    QTimer m_connecting;
    QByteArray m_secret; // of the room, once it is known
    QByteArray m_offer; // offerId() of the offer that still needs an answer
    bool m_knowsHost = false; // There was an offer.
    bool m_isRunning = false; // looks for a way or has found one
    QPointer<LinkConnection> m_connection; // the last one from dial(), belongs to the caller
};

} // namespace connections
