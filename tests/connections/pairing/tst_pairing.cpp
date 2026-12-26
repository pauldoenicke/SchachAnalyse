// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/pairing/guest_pairing.h"
#include "connections/pairing/host_pairing.h"
#include "connections/pairing/message_chunks.h"
#include "room/protocol/json_format.h"
#include "tests/connections/direct_exchange.h"
#include "tests/connections/example_data.h"

#include <QSignalSpy>
#include <QTest>

using namespace connections;
using namespace std::chrono_literals;
using room::Connection;

namespace {

// Does nothing by itself. The tests decide what happens.
class FakeLink : public Link
{
public:
    void start() override
    {
        ++starts;
        isRunning = true;
    }
    void setRemote(const PeerDescription &description) override { remote = description; }
    void send(const QByteArray &message) override { sent.append(message); }
    void close() override { isRunning = false; }
    void wakeUp() override { ++wakeUps; }

    int wakeUps = 0;
    int starts = 0;
    bool isRunning = false;
    std::optional<PeerDescription> remote;
    QByteArrayList sent;
};

PeerDescription peer(const char *user)
{
    PeerDescription peer = examplePeer();
    peer.iceUser = user;
    return peer;
}

struct HostApp
{
    explicit HostApp(HostExchange &exchange, const PairingLimits &limits = {})
        : pairing(takeLink(), exchange, exampleOffer().secret,
                  [this](std::unique_ptr<Connection> arrived) {
                      ++arrivals;
                      connection = std::move(arrived);
                  },
                  limits)
    {
    }

    std::unique_ptr<Link> takeLink()
    {
        auto created = std::make_unique<FakeLink>();
        link = created.get();
        return created;
    }

    FakeLink *link;
    int arrivals = 0;
    HostPairing pairing;
    std::unique_ptr<Connection> connection;
};

struct GuestApp
{
    explicit GuestApp(GuestExchange &exchange, const PairingLimits &limits = {})
        : pairing(takeLink(), exchange, limits)
    {
        QObject::connect(&pairing, &GuestPairing::invited, &pairing, [this](const QByteArray &invitedWith) {
            secret = invitedWith;
            connection = pairing.dial();
        });
    }

    std::unique_ptr<Link> takeLink()
    {
        auto created = std::make_unique<FakeLink>();
        link = created.get();
        return created;
    }

    FakeLink *link;
    QByteArray secret;
    GuestPairing pairing;
    std::unique_ptr<Connection> connection;
};

// A host and a guest that are connected
struct ConnectedApps
{
    explicit ConnectedApps(const PairingLimits &hostLimits = {}, const PairingLimits &guestLimits = {})
        : host(exchange.host, hostLimits), guest(exchange.guest, guestLimits)
    {
        guest.pairing.start();
        host.pairing.invite();
        emit host.link->described(peer("host"));
        if (!QTest::qWaitFor([this] { return guest.connection != nullptr; }))
            qFatal("No offer");
        emit guest.link->described(peer("guest"));
        if (!QTest::qWaitFor([this] { return host.link->remote.has_value(); }))
            qFatal("No answer");
        emit host.link->opened();
        emit guest.link->opened();
    }

    DirectExchange exchange;
    HostApp host;
    GuestApp guest;
};

} // namespace

class TestPairing : public QObject
{
    Q_OBJECT

private slots:
    void bothSidesGetConnected()
    {
        DirectExchange exchange;
        HostApp host(exchange.host);
        GuestApp guest(exchange.guest);
        guest.pairing.start();
        host.pairing.invite();
        QCOMPARE(host.link->starts, 1);
        emit host.link->described(peer("host"));
        QTRY_VERIFY(guest.connection);
        QCOMPARE(guest.secret, exampleOffer().secret);
        QCOMPARE(guest.link->remote, peer("host"));
        QCOMPARE(guest.link->starts, 1);
        emit guest.link->described(peer("guest"));
        QTRY_COMPARE(host.link->remote, peer("guest"));

        QSignalSpy opened(guest.connection.get(), &Connection::opened);
        emit guest.link->opened();
        QCOMPARE(opened.size(), 1);
        emit host.link->opened();
        QCOMPARE(host.arrivals, 1);

        QSignalSpy received(host.connection.get(), &Connection::received);
        host.connection->send("hello");
        QCOMPARE(host.link->sent, QByteArrayList{QByteArray("\0hello", 6)});
        emit host.link->received(QByteArray("\0hi", 3));
        QCOMPARE(received[0][0].toByteArray(), "hi");
    }

    void lostConnectionComesBackWithKnownData()
    {
        ConnectedApps room;
        QSignalSpy hostLost(room.host.connection.get(), &Connection::lost);
        QSignalSpy guestLost(room.guest.connection.get(), &Connection::lost);
        emit room.host.link->closed();
        emit room.guest.link->closed();
        QCOMPARE(hostLost.size(), 1);
        QCOMPARE(guestLost.size(), 1);
        // The host waits at once, the guest only if somebody wants a connection.
        QCOMPARE(room.host.link->starts, 2);
        QVERIFY(!room.guest.link->isRunning);
        room.guest.connection = room.guest.pairing.dial();
        QCOMPARE(room.guest.link->starts, 2);
        emit room.guest.link->described(peer("moved"));
        QTest::qWait(10);
        QCOMPARE(room.exchange.answers, 1);

        QSignalSpy opened(room.guest.connection.get(), &Connection::opened);
        emit room.guest.link->opened();
        emit room.host.link->opened();
        QCOMPARE(opened.size(), 1);
        QCOMPARE(room.host.arrivals, 2);
    }

    // Both have new addresses. An exchange without the players needs no help.
    void lostConnectionComesBackWithNewData()
    {
        ConnectedApps room;
        emit room.host.link->closed();
        emit room.guest.link->closed();
        room.guest.connection = room.guest.pairing.dial();
        emit room.host.link->described(peer("host2"));
        QTRY_COMPARE(room.guest.link->remote, peer("host2"));
        emit room.guest.link->described(peer("guest2"));
        QTRY_COMPARE(room.host.link->remote, peer("guest2"));
        QSignalSpy opened(room.guest.connection.get(), &Connection::opened);
        emit room.guest.link->opened();
        emit room.host.link->opened();
        QCOMPARE(opened.size(), 1);
        QCOMPARE(room.host.arrivals, 2);
    }

    void droppedConnectionClosesTheLink()
    {
        ConnectedApps room;
        room.guest.connection.reset();
        QVERIFY(!room.guest.link->isRunning);
        room.host.connection.reset();
        QCOMPARE(room.host.link->starts, 2);
        QVERIFY(room.host.link->isRunning);
    }

    // The room gives up a connection after a long silence, for example of an app that was asleep, although the link
    // still seems to be open.
    void silentConnectionIsReplaced_data()
    {
        QTest::addColumn<bool>("atOnce");
        QTest::newRow("at once") << true;
        QTest::newRow("later") << false;
    }

    void silentConnectionIsReplaced()
    {
        QFETCH(bool, atOnce);
        ConnectedApps room;
        room::discard(std::move(room.host.connection));
        room::discard(std::move(room.guest.connection));
        if (!atOnce)
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        room.guest.connection = room.guest.pairing.dial();
        QSignalSpy opened(room.guest.connection.get(), &Connection::opened);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(room.guest.link->starts, 2);
        QVERIFY(room.guest.link->isRunning);
        QCOMPARE(room.host.link->starts, 2);
        QVERIFY(room.host.link->isRunning);
        emit room.guest.link->opened();
        emit room.host.link->opened();
        QCOMPARE(opened.size(), 1);
        QCOMPARE(room.host.arrivals, 2);
    }

    // The room may drop a connection because of the signal that it has just emitted, at once or a little later.
    void canBeDeletedWithinItsSignals_data()
    {
        QTest::addColumn<bool>("atOnce");
        QTest::newRow("at once") << true;
        QTest::newRow("later") << false;
    }

    void canBeDeletedWithinItsSignals()
    {
        QFETCH(bool, atOnce);
        const auto deleteOn = [&](auto signal, std::unique_ptr<Connection> &connection) {
            connect(connection.get(), signal, this, [atOnce, &connection] {
                if (atOnce)
                    connection.reset();
                else
                    connection.release()->deleteLater();
            });
        };
        const auto settle = [] { QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); };
        const QByteArray message("\0hi", 3);
        for (const QByteArray &received : {message, QByteArray("\7")}) {
            ConnectedApps room;
            for (std::unique_ptr<Connection> *connection : {&room.host.connection, &room.guest.connection}) {
                deleteOn(&Connection::received, *connection);
                deleteOn(&Connection::lost, *connection);
            }
            emit room.host.link->received(received);
            emit room.guest.link->received(received);
            settle();
            QCOMPARE(room.host.link->starts, 2); // waits for the guest again
            QVERIFY(!room.guest.link->isRunning);

            room.guest.connection = room.guest.pairing.dial();
            deleteOn(&Connection::opened, room.guest.connection);
            emit room.guest.link->opened();
            settle();
            QVERIFY(!room.guest.link->isRunning);
        }
        ConnectedApps room;
        deleteOn(&Connection::lost, room.host.connection);
        deleteOn(&Connection::lost, room.guest.connection);
        emit room.host.link->closed();
        emit room.guest.link->closed();
        settle();
        QCOMPARE(room.host.link->starts, 2);
        QVERIFY(!room.guest.link->isRunning);
    }

    void onlyTheLastConnectionGetsMessages()
    {
        ConnectedApps room;
        const std::unique_ptr<Connection> old = std::move(room.guest.connection);
        QSignalSpy received(old.get(), &Connection::received);
        room.guest.connection = room.guest.pairing.dial();
        QTest::qWait(1);
        emit room.guest.link->opened();
        emit room.guest.link->received(QByteArray("\0hi", 3));
        QCOMPARE(received.size(), 0);
    }

    void nonsenseEndsTheConnection()
    {
        ConnectedApps room;
        QSignalSpy lost(room.guest.connection.get(), &Connection::lost);
        emit room.guest.link->received("\7");
        QCOMPARE(lost.size(), 1);
        QVERIFY(!room.guest.link->isRunning);
        // The largest message of a player is much smaller than that of a host.
        QSignalSpy hostLost(room.host.connection.get(), &Connection::lost);
        for (const QByteArray &chunk : connections::splitMessage(QByteArray(room::kLargestPlayerMessage, ' ')))
            emit room.host.link->received(chunk);
        QCOMPARE(hostLost.size(), 0);
        for (const QByteArray &chunk : connections::splitMessage(QByteArray(room::kLargestPlayerMessage + 1, ' ')))
            emit room.host.link->received(chunk);
        QCOMPARE(hostLost.size(), 1);
    }

    void problemsAreReported()
    {
        DirectExchange exchange;
        HostApp host(exchange.host, {.connecting = 1ms});
        GuestApp guest(exchange.guest, {.exchange = 0ms, .connecting = 1ms});
        QSignalSpy hostFailed(&host.pairing, &HostPairing::failed);
        QSignalSpy guestFailed(&guest.pairing, &GuestPairing::failed);
        host.pairing.invite();
        emit host.link->failed(PairingProblem::NoNetwork);
        QCOMPARE(hostFailed.takeFirst()[0].value<PairingProblem>(), PairingProblem::NoNetwork);

        host.pairing.invite();
        emit exchange.host.failed(PairingProblem::Expired);
        QCOMPARE(hostFailed.takeFirst()[0].value<PairingProblem>(), PairingProblem::Expired);
        QVERIFY(!host.link->isRunning);

        // Everything is known, but nothing opens.
        host.pairing.invite();
        guest.pairing.start();
        emit host.link->described(peer("host"));
        QTRY_VERIFY(guest.connection);
        QSignalSpy lost(guest.connection.get(), &Connection::lost);
        emit guest.link->described(peer("guest"));
        QTRY_COMPARE(hostFailed.size(), 1);
        QTRY_COMPARE(guestFailed.size(), 1);
        QCOMPARE(hostFailed[0][0].value<PairingProblem>(), PairingProblem::NoDirectWay);
        QCOMPARE(guestFailed[0][0].value<PairingProblem>(), PairingProblem::NoDirectWay);
        QCOMPARE(lost.size(), 1);
        QVERIFY(!host.link->isRunning);
        QVERIFY(!guest.link->isRunning);
    }

    // Neither a missing network nor a failed search ends the wait for a guest who may come back.
    void hostKeepsWaitingForItsGuest()
    {
        ConnectedApps room({.connecting = 1ms, .networkRetry = 1ms});
        QSignalSpy failed(&room.host.pairing, &HostPairing::failed);
        emit room.host.link->closed();
        emit room.host.link->failed(PairingProblem::NoNetwork);
        QTRY_COMPARE(room.host.link->starts, 3);
        emit room.host.link->described(peer("host"));
        const int offers = room.exchange.offers;
        emit room.exchange.host.answered({{}, peer("moved")});
        QTRY_COMPARE(room.host.link->starts, 4);
        emit room.host.link->described(peer("host"));
        QCOMPARE(room.exchange.offers, offers + 1);
        QCOMPARE(failed.size(), 0);
        emit room.host.link->opened();
        QCOMPARE(room.host.arrivals, 2);
    }

    // The app was in the background. Neither the pause without a network nor the search may take their full time now.
    void wakesUp()
    {
        ConnectedApps room({.networkRetry = 1h});
        emit room.host.link->closed();
        emit room.host.link->failed(PairingProblem::NoNetwork);
        QCOMPARE(room.host.link->starts, 2);
        room.host.pairing.wakeUp();
        QCOMPARE(room.host.link->wakeUps, 1);
        QTRY_COMPARE(room.host.link->starts, 3);
        room.guest.pairing.wakeUp();
        QCOMPARE(room.guest.link->wakeUps, 1);
    }

    // Nobody may have to delete the pairing to stop the requests to the STUN server.
    void waitingEndsForBoth()
    {
        ConnectedApps room({.exchange = 20ms, .networkRetry = 1ms}, {.exchange = 20ms});
        QSignalSpy hostFailed(&room.host.pairing, &HostPairing::failed);
        QSignalSpy guestFailed(&room.guest.pairing, &GuestPairing::failed);
        room.exchange.works = false;
        emit room.host.link->closed();
        emit room.host.link->described(peer("host"));
        emit room.guest.link->closed();
        room.guest.connection = room.guest.pairing.dial();
        QVERIFY(room.guest.link->isRunning);
        QTRY_COMPARE(hostFailed.size(), 1);
        QCOMPARE(hostFailed[0][0].value<PairingProblem>(), PairingProblem::Expired);
        QTRY_COMPARE(guestFailed.size(), 1);
        QVERIFY(!room.host.link->isRunning);
        QVERIFY(!room.guest.link->isRunning);

        // The exchange may be the first one to notice.
        room.host.pairing.invite();
        emit room.host.link->opened();
        emit room.host.link->closed();
        emit room.exchange.host.failed(PairingProblem::Expired);
        QVERIFY(!room.host.link->isRunning);
        const int starts = room.host.link->starts;
        QTest::qWait(40);
        QCOMPARE(room.host.link->starts, starts);
        QCOMPARE(hostFailed.size(), 2);
    }

    // Otherwise the stranger would get the secrets of the room, and the game would be over.
    void offerOfAnotherRoomIsIgnored()
    {
        ConnectedApps room;
        QSignalSpy invited(&room.guest.pairing, &GuestPairing::invited);
        emit room.guest.link->closed();
        room.guest.connection = room.guest.pairing.dial();
        const int starts = room.guest.link->starts;
        Offer other{exampleOffer().secret, peer("stranger")};
        other.secret.fill('0');
        emit room.exchange.guest.offered(other);
        QCOMPARE(room.guest.link->remote, peer("host"));
        QCOMPARE(room.guest.link->starts, starts);
        QCOMPARE(invited.size(), 0);
    }

    // After a restart of the app, the room is known, but not the way to its host.
    void guestComesBackAfterARestart()
    {
        DirectExchange exchange;
        HostApp host(exchange.host);
        GuestApp guest(exchange.guest);
        guest.pairing.start(exampleOffer().secret);
        const std::unique_ptr<Connection> connection = guest.pairing.dial();
        QVERIFY(!guest.link->isRunning);
        Offer other{exampleOffer().secret, peer("stranger")};
        other.secret.fill('0');
        emit exchange.guest.offered(other);
        QVERIFY(!guest.link->isRunning);
        host.pairing.invite();
        emit host.link->described(peer("host"));
        QTRY_COMPARE(guest.link->remote, peer("host"));
        QVERIFY(guest.link->isRunning);
    }

    void newInvitationEndsTheConnection()
    {
        ConnectedApps room;
        QSignalSpy lost(room.host.connection.get(), &Connection::lost);
        room.host.pairing.invite();
        QCOMPARE(lost.size(), 1);
        QCOMPARE(room.host.link->starts, 2);
    }
};

QTEST_GUILESS_MAIN(TestPairing)
#include "tst_pairing.moc"
