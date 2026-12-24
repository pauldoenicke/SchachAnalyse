// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/local/local_connection.h"

#include <QPointer>

namespace connections {

namespace {

class LocalConnection : public room::Connection
{
public:
    static void connectPair(LocalConnection *a, LocalConnection *b)
    {
        a->m_other = b;
        b->m_other = a;
    }

    ~LocalConnection() override
    {
        // Behind everything that is still on its way
        if (m_other)
            QMetaObject::invokeMethod(m_other, &Connection::lost, Qt::QueuedConnection);
    }

    void send(const QByteArray &message) override
    {
        if (m_other)
            QMetaObject::invokeMethod(m_other, &Connection::received, Qt::QueuedConnection, message);
    }

private:
    QPointer<LocalConnection> m_other;
};

} // namespace

room::Dial dialWithinApp(std::function<void(std::unique_ptr<room::Connection>)> host)
{
    return [host = std::move(host)]() -> std::unique_ptr<room::Connection> {
        auto connection = std::make_unique<LocalConnection>();
        QMetaObject::invokeMethod(connection.get(), [host, guest = QPointer(connection.get())] {
            auto other = std::make_unique<LocalConnection>();
            LocalConnection::connectPair(guest, other.get());
            emit guest->opened();
            if (guest)
                host(std::move(other));
        }, Qt::QueuedConnection);
        return connection;
    };
}

} // namespace connections
