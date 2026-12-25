// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/pairing/host_pairing.h"

#include "connections/pairing/link_connection.h"

#include <utility>

namespace connections {

HostPairing::HostPairing(std::unique_ptr<Link> link, HostExchange &exchange, const QByteArray &secret,
                         Arrival arrival, const PairingLimits &limits, QObject *parent)
    : QObject(parent), m_link(std::move(link)), m_exchange(exchange), m_secret(secret), m_arrival(std::move(arrival)),
      m_limits(limits)
{
    m_connecting.setSingleShot(true);
    connect(&m_connecting, &QTimer::timeout, this, [this] {
        // A new offer may help a guest whose network has just changed.
        if (m_waiting.isActive())
            listenAgain();
        else
            fail(PairingProblem::NoDirectWay);
    });
    m_waiting.setSingleShot(true);
    connect(&m_waiting, &QTimer::timeout, this, [this] { fail(PairingProblem::Expired); });
    m_networkRetry.setSingleShot(true);
    connect(&m_networkRetry, &QTimer::timeout, m_link.get(), &Link::start);

    connect(m_link.get(), &Link::described, this, [this](const PeerDescription &own) {
        m_exchange.publish({m_secret, own}, m_limits.exchange);
    });
    connect(&m_exchange, &HostExchange::answered, this, [this](const Answer &answer) {
        m_connecting.start(m_limits.connecting);
        m_link->setRemote(answer.peer);
    });
    connect(&m_exchange, &HostExchange::failed, this, &HostPairing::fail);
    connect(m_link.get(), &Link::failed, this, [this](PairingProblem problem) {
        if (m_waiting.isActive())
            m_networkRetry.start(m_limits.networkRetry);
        else
            fail(problem);
    });
    connect(m_link.get(), &Link::opened, this, &HostPairing::open);
    connect(m_link.get(), &Link::closed, this, [this] {
        const QPointer<HostPairing> self(this);
        dropConnection();
        if (self)
            waitForGuest();
    });
}

HostPairing::~HostPairing()
{
    m_exchange.disconnect(this);
    m_exchange.cancel();
    m_link->disconnect(this);
    dropConnection();
}

void HostPairing::invite()
{
    stop();
    const QPointer<HostPairing> self(this);
    dropConnection();
    if (self)
        m_link->start();
}

void HostPairing::wakeUp()
{
    if (m_networkRetry.isActive())
        m_networkRetry.start(0);
    m_link->wakeUp();
}

void HostPairing::open()
{
    m_connecting.stop();
    m_waiting.stop();
    m_exchange.cancel();
    auto connection = std::make_unique<LinkConnection>(Side::Host);
    connection->use(m_link.get());
    m_connection = connection.get();
    // The receiver may drop the connection on its own, for example after a long silence.
    connect(connection.get(), &QObject::destroyed, this, &HostPairing::waitForGuest);
    connect(connection.get(), &room::Connection::lost, this, &HostPairing::waitForGuest);
    m_arrival(std::move(connection));
}

void HostPairing::waitForGuest()
{
    if (m_connection)
        m_connection->disconnect(this);
    m_connection.clear();
    m_waiting.start(m_limits.exchange);
    listenAgain();
}

void HostPairing::listenAgain()
{
    m_exchange.cancel();
    m_link->close();
    m_link->start();
}

void HostPairing::fail(PairingProblem problem)
{
    stop();
    emit failed(problem);
}

void HostPairing::stop()
{
    m_connecting.stop();
    m_networkRetry.stop();
    m_waiting.stop();
    m_exchange.cancel();
    m_link->close();
}

// Without listening again
void HostPairing::dropConnection()
{
    if (!m_connection)
        return;
    m_connection->disconnect(this);
    std::exchange(m_connection, nullptr)->lose();
}

} // namespace connections
