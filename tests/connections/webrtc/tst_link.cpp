// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/create_link.h"

#include <QElapsedTimer>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTest>
#include <QThread>
#include <QUdpSocket>

using namespace connections;
using namespace std::chrono_literals;

namespace {

// Only on this device, without network and STUN
WebRtcSettings localSettings()
{
    return {.stunHost = {}, .onlyAddress = QStringLiteral("127.0.0.1")};
}

struct End
{
    explicit End(Side side) : link(createWebRtcLink(side, localSettings()))
    {
        QObject::connect(link.get(), &Link::described, link.get(), [this](const PeerDescription &own) {
            description = own;
            ++descriptions;
        });
        QObject::connect(link.get(), &Link::opened, link.get(), [this] { ++opened; });
        QObject::connect(link.get(), &Link::closed, link.get(), [this] { ++closed; });
        QObject::connect(link.get(), &Link::received, link.get(), [this](const QByteArray &m) { received.append(m); });
    }

    PeerDescription describe()
    {
        const int before = descriptions;
        link->start();
        if (!QTest::qWaitFor([&] { return descriptions > before; }, 10s))
            qFatal("No description");
        return *description;
    }

    std::unique_ptr<Link> link;
    std::optional<PeerDescription> description;
    int descriptions = 0;
    int opened = 0;
    int closed = 0;
    QByteArrayList received;
};

struct Pair
{
    void introduce()
    {
        guest.link->setRemote(host.describe());
        host.link->setRemote(guest.describe());
    }
    bool open()
    {
        introduce();
        return QTest::qWaitFor([this] { return host.opened == 1 && guest.opened == 1; }, 20s);
    }

    End host{Side::Host};
    End guest{Side::Guest};
};

QByteArray randomMessage(QRandomGenerator &random, int size)
{
    QByteArray message(size, Qt::Uninitialized);
    random.generate(message.begin(), message.end());
    return message;
}

} // namespace

class TestLink : public QObject
{
    Q_OBJECT

private slots:
    void descriptionIsComplete()
    {
        End host(Side::Host);
        const PeerDescription own = host.describe();
        QVERIFY(isValid(own));
        QCOMPARE(own.candidates.size(), 1);
        QCOMPARE(std::get<QHostAddress>(own.candidates[0].address), QHostAddress(QHostAddress::LocalHost));
        // Every link has its own identity, but keeps it.
        QCOMPARE(host.describe(), own);
        QVERIFY(End(Side::Host).describe().fingerprint != own.fingerprint);
    }

    void wakesUpWhileDescribing_data()
    {
        QTest::addColumn<bool>("isHost");
        QTest::newRow("host") << true;
        QTest::newRow("guest") << false;
    }

    // Whoever creates a room switches to the messenger at once.
    void wakesUpWhileDescribing()
    {
        QFETCH(bool, isHost);
        End host(Side::Host);
        WebRtcSettings settings = localSettings();
        settings.gathering = 300ms;
        const std::unique_ptr<Link> link = createWebRtcLink(isHost ? Side::Host : Side::Guest, settings);
        if (!isHost)
            link->setRemote(host.describe());
        QSignalSpy described(link.get(), &Link::described);
        QSignalSpy failed(link.get(), &Link::failed);
        link->start();
        QThread::sleep(400ms); // The app is stopped for longer than the gathering may take.
        link->wakeUp();
        QTRY_VERIFY_WITH_TIMEOUT(!described.isEmpty() || !failed.isEmpty(), 10s);
        QCOMPARE(failed.size(), 0);
        QVERIFY(isValid(described[0][0].value<PeerDescription>()));
        // The description that is out stays valid, and there is no second one.
        link->wakeUp();
        QTest::qWait(600);
        QCOMPARE(described.size(), 1);
        QCOMPARE(failed.size(), 0);
    }

    void occupiedPortIsReplaced()
    {
        WebRtcSettings settings = localSettings();
        settings.gathering = 500ms;
        const std::unique_ptr<Link> link = createWebRtcLink(Side::Host, settings);
        QSignalSpy described(link.get(), &Link::described);
        link->start();
        QVERIFY(described.wait(10s));
        const quint16 port = described[0][0].value<PeerDescription>().candidates[0].port;
        link->close();
        QUdpSocket other;
        QVERIFY(QTest::qWaitFor([&] {
            return other.bind(QHostAddress::LocalHost, port, QAbstractSocket::DontShareAddress);
        }));
        link->start();
        QVERIFY(described.wait(10s));
        QVERIFY(described[1][0].value<PeerDescription>().candidates[0].port != port);
    }

    void messagesArriveCompleteAndInOrder()
    {
        Pair pair;
        QVERIFY(pair.open());
        QRandomGenerator random(1);
        QByteArrayList messages;
        for (int i = 0; i < 2000; ++i)
            messages.append(randomMessage(random, random.bounded(1, 300)));
        for (int i = 0; i < 10; ++i)
            messages.append(randomMessage(random, kLargestLinkMessage));
        for (const QByteArray &message : std::as_const(messages)) {
            pair.host.link->send(message);
            pair.guest.link->send(message);
        }
        QVERIFY(pair.host.received.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(pair.host.received.size(), messages.size(), 20s);
        QTRY_COMPARE_WITH_TIMEOUT(pair.guest.received.size(), messages.size(), 20s);
        QCOMPARE(pair.host.received, messages);
        QCOMPARE(pair.guest.received, messages);
    }

    void lastMessageStillGoesOut()
    {
        Pair pair;
        QVERIFY(pair.open());
        pair.host.link->send("bye");
        pair.host.link.reset();
        QTRY_COMPARE_WITH_TIMEOUT(pair.guest.closed, 1, 20s);
        QCOMPARE(pair.guest.received, QByteArrayList{"bye"});
    }

    // Players need minutes to pass on the texts, and the description of the first attempt has to stay valid.
    void sameDescriptionsWorkAgain()
    {
        Pair pair;
        QVERIFY(pair.open());
        for (int i = 2; i <= 4; ++i) {
            End &first = i % 2 ? pair.host : pair.guest;
            End &second = i % 2 ? pair.guest : pair.host;
            first.link->start(); // closes the open connection
            QTRY_COMPARE_WITH_TIMEOUT(second.closed, 1, 20s);
            second.closed = 0;
            second.link->start();
            QTRY_VERIFY_WITH_TIMEOUT(pair.host.opened == i && pair.guest.opened == i, 30s);
            pair.host.received.clear();
            pair.guest.link->send("again");
            QTRY_COMPARE_WITH_TIMEOUT(pair.host.received, QByteArrayList{"again"}, 10s);
        }
    }

    // As if the sockets were gone: the search begins again, and the descriptions stay valid.
    void searchBeginsAgainAfterSleep()
    {
        Pair pair;
        pair.host.describe();
        pair.host.link->wakeUp();
        const PeerDescription host = *pair.host.description;
        pair.guest.link->setRemote(host);
        const PeerDescription guest = pair.guest.describe();
        pair.guest.link->wakeUp();
        pair.host.link->setRemote(guest);
        pair.host.link->wakeUp();
        QTRY_VERIFY_WITH_TIMEOUT(pair.host.opened == 1 && pair.guest.opened == 1, 30s);
        QCOMPARE(pair.host.descriptions, 1);
        // An open connection stays, and a closed link stays closed.
        pair.host.link->wakeUp();
        pair.guest.link->send("still there");
        QTRY_COMPARE_WITH_TIMEOUT(pair.host.received, QByteArrayList{"still there"}, 10s);
        pair.guest.link->close();
        pair.guest.link->wakeUp();
        QTRY_COMPARE_WITH_TIMEOUT(pair.host.closed, 1, 20s);
        QTest::qWait(400);
        QCOMPARE(pair.guest.opened, 1);
    }

    void newDescriptionReplacesTheOldOne()
    {
        Pair pair;
        pair.introduce();
        pair.guest.link.reset();
        End other(Side::Guest);
        other.link->setRemote(*pair.host.description);
        pair.host.link->setRemote(other.describe());
        QTRY_VERIFY_WITH_TIMEOUT(other.opened >= 1 && pair.host.opened >= 1, 30s);
    }

    void wrongFingerprintIsRefused_data()
    {
        QTest::addColumn<bool>("isHostWrong");
        QTest::newRow("of the host") << true;
        QTest::newRow("of the guest") << false;
    }

    void wrongFingerprintIsRefused()
    {
        QFETCH(bool, isHostWrong);
        Pair pair;
        PeerDescription host = pair.host.describe();
        if (isHostWrong)
            host.fingerprint[5] = char(host.fingerprint[5] ^ 1);
        pair.guest.link->setRemote(host);
        PeerDescription guest = pair.guest.describe();
        if (!isHostWrong)
            guest.fingerprint[5] = char(guest.fingerprint[5] ^ 1);
        pair.host.link->setRemote(guest);
        // Long enough for several attempts
        QTest::qWait(1200);
        QCOMPARE(isHostWrong ? pair.guest.opened : pair.host.opened, 0);
        QCOMPARE(pair.host.received.size() + pair.guest.received.size(), 0);
    }

    void wrongPasswordIsRefused()
    {
        Pair pair;
        PeerDescription host = pair.host.describe();
        host.icePassword[0] = host.icePassword[0] == 'a' ? 'b' : 'a';
        pair.guest.link->setRemote(host);
        pair.host.link->setRemote(pair.guest.describe());
        QTest::qWait(1000);
        QCOMPARE(pair.guest.opened + pair.host.opened, 0);
    }

    // Whoever sends more than the other side reads loses the connection. tst_native_link.cpp checks both limits.
    void backlogIsLimited()
    {
        Pair pair;
        QVERIFY(pair.open());
        const QByteArray message(kLargestLinkMessage, 'x');
        int closedWhileSending = 0;
        for (int i = 0; i < 1000; ++i) {
            pair.host.link->send(message);
            closedWhileSending += pair.host.closed;
        }
        QCOMPARE(closedWhileSending, 0);
        QTRY_COMPARE_WITH_TIMEOUT(pair.host.closed, 1, 10s);
        QTRY_COMPARE_WITH_TIMEOUT(pair.guest.closed, 1, 20s);
    }

    void canBeClosedInEveryState()
    {
        End alone(Side::Host);
        alone.link->close();
        alone.link->start();
        alone.link->close();
        alone.link->close();
        QTest::qWait(300);
        QCOMPARE(alone.descriptions, 0);

        // At a random moment while it is being set up. Each round takes a little longer than the one before.
        for (int delay = 0; delay < 200; delay += 10) {
            Pair pair;
            pair.introduce();
            QTest::qWait(delay);
            pair.host.link->close();
            pair.guest.link->close();
            const int before = pair.host.opened + pair.guest.opened;
            QTest::qWait(20);
            QCOMPARE(pair.host.closed + pair.guest.closed, 0);
            QCOMPARE(pair.host.opened + pair.guest.opened, before);
        }
    }

    void canBeDestroyedInEveryState()
    {
        createWebRtcLink(Side::Host);
        createWebRtcLink(Side::Host, localSettings())->start();
        createWebRtcLink(Side::Guest, localSettings())->start();
        for (int delay = 0; delay < 200; delay += 10) {
            Pair pair;
            pair.introduce();
            QTest::qWait(delay);
            pair.host.link->send("on the way");
            (delay % 20 ? pair.host : pair.guest).link.reset();
        }
        // From within its own signals
        for (const auto signal : {&Link::opened, &Link::closed}) {
            Pair pair;
            bool isDestroyed = false;
            connect(pair.guest.link.get(), signal, this, [&] {
                pair.guest.link.release()->deleteLater();
                isDestroyed = true;
            });
            pair.introduce();
            QTRY_VERIFY_WITH_TIMEOUT(pair.host.opened == 1, 20s);
            pair.host.link->close();
            QTRY_VERIFY_WITH_TIMEOUT(isDestroyed, 20s);
        }
    }
};

QTEST_GUILESS_MAIN(TestLink)
#include "tst_link.moc"
