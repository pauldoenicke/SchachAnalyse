// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/local/local_connection.h"

#include <QSignalSpy>
#include <QTest>

using room::Connection;

class TestLocalConnection : public QObject
{
    Q_OBJECT

private slots:
    void messagesArriveInOrder()
    {
        std::unique_ptr<Connection> host;
        const room::Dial dial = connections::dialWithinApp([&](std::unique_ptr<Connection> end) {
            host = std::move(end);
            host->send("greeting"); // as RoomHost does
        });
        const std::unique_ptr<Connection> guest = dial();
        QSignalSpy opened(guest.get(), &Connection::opened);
        QSignalSpy atGuest(guest.get(), &Connection::received);
        QVERIFY(!host);
        QVERIFY(opened.wait());
        QSignalSpy atHost(host.get(), &Connection::received);
        QSignalSpy hostLost(host.get(), &Connection::lost);
        guest->send("1");
        guest->send("2");
        QVERIFY(atHost.isEmpty());
        QTRY_COMPARE(atHost.size(), 2);
        QCOMPARE(atHost[1][0].toByteArray(), "2");
        QCOMPARE(atGuest.size(), 1);
        QVERIFY(hostLost.isEmpty());
    }

    void lastMessageComesBeforeTheLoss()
    {
        std::unique_ptr<Connection> host;
        const room::Dial dial
            = connections::dialWithinApp([&](std::unique_ptr<Connection> end) { host = std::move(end); });
        const std::unique_ptr<Connection> guest = dial();
        QTRY_VERIFY(host);
        QStringList events;
        connect(guest.get(), &Connection::received, this, [&](const QByteArray &m) { events += QString::fromUtf8(m); });
        connect(guest.get(), &Connection::lost, this, [&] { events += QStringLiteral("lost"); });
        host->send("bye");
        host.reset();
        guest->send("too late");
        QTRY_COMPARE(events, QStringList({QStringLiteral("bye"), QStringLiteral("lost")}));
    }

    void canBeDeletedWithinItsSignals()
    {
        for (const bool atOnce : {true, false}) {
            for (const int signal : {0, 1, 2}) {
                std::unique_ptr<Connection> host;
                const room::Dial dial = connections::dialWithinApp([&](std::unique_ptr<Connection> end) {
                    host = std::move(end);
                    host->send("1");
                    host->send("2");
                });
                std::unique_ptr<Connection> guest = dial();
                int calls = 0;
                const auto drop = [&] {
                    ++calls;
                    if (atOnce)
                        guest.reset();
                    else
                        guest.release()->deleteLater();
                };
                if (signal == 0) {
                    connect(guest.get(), &Connection::opened, this, drop);
                } else if (signal == 1) {
                    connect(guest.get(), &Connection::received, this, drop, Qt::SingleShotConnection);
                } else {
                    connect(guest.get(), &Connection::received, this, [&] { host.reset(); });
                    connect(guest.get(), &Connection::lost, this, drop);
                }
                QTRY_COMPARE(calls, 1);
                QTest::qWait(1);
                QCOMPARE(calls, 1);
            }
        }
    }

    void canBeDroppedBeforeItOpens()
    {
        int arrivals = 0;
        const room::Dial dial = connections::dialWithinApp([&](std::unique_ptr<Connection>) { ++arrivals; });
        dial().reset();
        QTest::qWait(10);
        QCOMPARE(arrivals, 0);
        // The next attempt works.
        const std::unique_ptr<Connection> guest = dial();
        QTRY_COMPARE(arrivals, 1);
    }
};

QTEST_GUILESS_MAIN(TestLocalConnection)
#include "tst_local_connection.moc"
