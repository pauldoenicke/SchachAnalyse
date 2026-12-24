// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/create_link.h"
#include "connections/webrtc/native/inbox.h"
#include "connections/webrtc/session_description.h"

#include <QSignalSpy>
#include <QTest>

#include <mbedtls/ssl.h>
#include <rtc/rtc.hpp>

using namespace connections;
using namespace std::chrono_literals;

class TestNativeLink : public QObject
{
    Q_OBJECT

private slots:
    // The event loop does not run here, as in an app that is busy.
    void inboxLimitsTheSizeOfMessages()
    {
        Inbox inbox(this, [] { });
        for (int i = 0; i < 1000; ++i)
            inbox.add(QByteArray(65536, 'x'));
        const std::deque<Inbox::Event> events = inbox.take();
        QVERIFY(events.size() > 10 && events.size() < 100);
        QCOMPARE(std::get<Inbox::State>(events.back()), Inbox::State::Closed);
        inbox.close();
    }

    void inboxLimitsTheNumberOfMessages()
    {
        Inbox inbox(this, [] { });
        for (int i = 0; i < 20'000; ++i)
            inbox.add(QByteArray());
        const std::deque<Inbox::Event> events = inbox.take();
        QVERIFY(events.size() > 1000 && events.size() < 11'000);
        QCOMPARE(std::get<Inbox::State>(events.back()), Inbox::State::Closed);
        inbox.close();
    }

    // The other side reads everything, so only the limit of the sender can end the connection.
    void unsentMessagesAreLimited()
    {
        const std::unique_ptr<Link> link
            = createWebRtcLink(Side::Host, {.stunHost = {}, .onlyAddress = QStringLiteral("127.0.0.1")});
        QSignalSpy described(link.get(), &Link::described);
        QSignalSpy opened(link.get(), &Link::opened);
        QSignalSpy closed(link.get(), &Link::closed);
        link->start();
        QVERIFY(described.wait(10s));

        rtc::Configuration configuration;
        configuration.bindAddress = "127.0.0.1";
        configuration.disableAutoNegotiation = true;
        rtc::PeerConnection peer(configuration);
        std::atomic<bool> isGathered = false;
        peer.onGatheringStateChange([&isGathered](rtc::PeerConnection::GatheringState state) {
            isGathered = isGathered || state == rtc::PeerConnection::GatheringState::Complete;
        });
        peer.setRemoteDescription(
            {writeSessionDescription(described[0][0].value<PeerDescription>(), Side::Host).toStdString(), "offer"});
        rtc::DataChannelInit init;
        init.negotiated = true;
        init.id = kDataChannelId;
        const std::shared_ptr<rtc::DataChannel> channel = peer.createDataChannel("room", init);
        channel->onMessage([](const rtc::message_variant &) { });
        peer.setLocalDescription();
        QTRY_VERIFY_WITH_TIMEOUT(isGathered, 10s);
        link->setRemote(readSessionDescription(QByteArray::fromStdString(*peer.localDescription())));
        QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20s);

        const QByteArray message(kLargestLinkMessage, 'x');
        for (int i = 0; i < 2000; ++i)
            link->send(message);
        QVERIFY(closed.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(closed.size(), 1, 10s);
        channel->resetCallbacks();
        peer.close();
    }

    // Less code that a stranger can reach, see cmake/mbedtls/
    void onlyNeededEncryptionIsBuilt()
    {
        int suites = 0;
        for (const int *suite = mbedtls_ssl_list_ciphersuites(); *suite != 0; ++suite, ++suites) {
            const QByteArray name = mbedtls_ssl_get_ciphersuite_name(*suite);
            QVERIFY2(name.startsWith("TLS-ECDHE-ECDSA-"), name);
        }
        QVERIFY(suites > 0);
#if defined(MBEDTLS_SSL_DTLS_CONNECTION_ID) || defined(MBEDTLS_SELF_TEST) || defined(PSA_WANT_KEY_TYPE_RSA_PUBLIC_KEY)
        QFAIL("The settings in cmake/mbedtls/ are not used.");
#endif
    }
};

QTEST_GUILESS_MAIN(TestNativeLink)
#include "tst_native_link.moc"
