// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/pairing/guest_pairing.h"

#include "connections/pairing/link_connection.h"
#include "room/access/secret.h"

#include <utility>

namespace connections {

GuestPairing::GuestPairing(std::unique_ptr<Link> link, GuestExchange &exchange, const PairingLimits &limits,
                           QObject *parent)
    : QObject(parent), m_link(std::move(link)), m_exchange(exchange), m_limits(limits)
{
    m_connecting.setSingleShot(true);
    connect(&m_connecting, &QTimer::timeout, this, [this] { fail(PairingProblem::NoDirectWay); });

    connect(&m_exchange, &GuestExchange::offered, this, [this](const Offer &offer) {
        // The exchange should have noticed it already.
        if (!m_secret.isEmpty() && !room::isSameSecret(offer.secret, m_secret))
            return;
        m_secret = offer.secret;
        m_knowsHost = true;
        m_offer = offerId(offer);
        m_isRunning = true;
        m_link->setRemote(offer.peer);
        m_link->start();
        emit invited(offer.secret);
    });
    connect(&m_exchange, &GuestExchange::failed, this, &GuestPairing::fail);
    connect(m_link.get(), &Link::described, this, [this](const PeerDescription &own) {
        if (m_offer.isEmpty())
            return; // The host already knows this device.
        m_connecting.start(m_limits.exchange + m_limits.connecting);
        m_exchange.reply({std::exchange(m_offer, {}), own});
    });
    connect(m_link.get(), &Link::failed, this, &GuestPairing::fail);
    connect(m_link.get(), &Link::opened, this, &GuestPairing::open);
    connect(m_link.get(), &Link::closed, this, [this] {
        stop();
        loseConnection();
    });
}

GuestPairing::~GuestPairing()
{
    m_exchange.disconnect(this);
    m_exchange.cancel();
    m_link->disconnect(this);
    loseConnection();
}

void GuestPairing::start(const QByteArray &secret)
{
    m_secret = secret;
    m_knowsHost = false;
    m_exchange.fetch(m_secret);
}

std::unique_ptr<room::Connection> GuestPairing::dial()
{
    if (m_connection) {
        // Whoever still has it must not get the messages of the new one.
        m_connection->disconnect(this);
        QMetaObject::invokeMethod(m_connection, &LinkConnection::lose, Qt::QueuedConnection);
        stop();
    }
    auto connection = std::make_unique<LinkConnection>(Side::Guest);
    m_connection = connection.get();
    // The owner may give up before there is a way, or drop the connection after a long silence.
    connect(connection.get(), &QObject::destroyed, this, &GuestPairing::stop);
    connect(connection.get(), &room::Connection::lost, this, &GuestPairing::stop);
    if (!std::exchange(m_isRunning, true)) {
        if (m_knowsHost) {
            m_connecting.start(m_limits.exchange);
            m_link->start();
        }
        m_exchange.fetch(m_secret);
    }
    return connection;
}

void GuestPairing::wakeUp()
{
    m_link->wakeUp();
}

void GuestPairing::open()
{
    if (!m_connection) {
        stop();
        return;
    }
    m_connecting.stop();
    m_exchange.cancel();
    m_connection->use(m_link.get());
    emit m_connection->opened();
}

void GuestPairing::stop()
{
    m_connecting.stop();
    m_exchange.cancel();
    m_link->close();
    m_isRunning = false;
}

void GuestPairing::fail(PairingProblem problem)
{
    stop();
    const QPointer<GuestPairing> self(this);
    emit failed(problem);
    if (self)
        loseConnection();
}

void GuestPairing::loseConnection()
{
    if (!m_connection)
        return;
    m_connection->disconnect(this);
    std::exchange(m_connection, nullptr)->lose();
}

} // namespace connections
