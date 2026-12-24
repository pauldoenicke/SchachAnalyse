// SPDX-License-Identifier: GPL-3.0-or-later
// A guest that disappears in the middle of the handshake. This test replaces a function of Mbed TLS when it is linked,
// so that the guest stops at any step.
#include "connections/webrtc/create_link.h"

#include <QSignalSpy>
#include <QTest>

#include <mbedtls/ssl.h>

#include <atomic>

using namespace connections;
using namespace std::chrono_literals;

namespace {

std::atomic<int> stepsLeft = -1; // Negative means no limit.

} // namespace

extern "C" {

int __real_mbedtls_ssl_handshake(mbedtls_ssl_context *);

int __wrap_mbedtls_ssl_handshake(mbedtls_ssl_context *context)
{
    // The guest is always the client.
    if (mbedtls_ssl_conf_get_endpoint(mbedtls_ssl_context_get_config(context)) != MBEDTLS_SSL_IS_CLIENT
        || stepsLeft < 0)
        return __real_mbedtls_ssl_handshake(context);
    int result = 0;
    while (result == 0 && !mbedtls_ssl_is_handshake_over(context)) {
        if (stepsLeft == 0)
            return MBEDTLS_ERR_SSL_WANT_READ;
        --stepsLeft;
        result = mbedtls_ssl_handshake_step(context);
    }
    return result;
}

} // extern "C"

class TestBrokenHandshake : public QObject
{
    Q_OBJECT

private slots:
    // Without a limit, the host waits for the rest of the old handshake for a minute.
    void nextAttemptWorksSoon_data()
    {
        QTest::addColumn<int>("steps");
        for (const int steps : {2, 9, 13})
            QTest::addRow("after %d steps", steps) << steps;
    }

    void nextAttemptWorksSoon()
    {
        QFETCH(int, steps);
        const WebRtcSettings settings{.stunHost = {}, .handshake = 2s, .onlyAddress = QStringLiteral("127.0.0.1")};
        const std::unique_ptr<Link> host = createWebRtcLink(Side::Host, settings);
        const std::unique_ptr<Link> guest = createWebRtcLink(Side::Guest, settings);
        QSignalSpy hostDescribed(host.get(), &Link::described);
        QSignalSpy guestDescribed(guest.get(), &Link::described);
        QSignalSpy hostOpened(host.get(), &Link::opened);
        QSignalSpy guestOpened(guest.get(), &Link::opened);

        stepsLeft = steps;
        host->start();
        QVERIFY(hostDescribed.wait(10s));
        guest->setRemote(hostDescribed[0][0].value<PeerDescription>());
        guest->start();
        QVERIFY(guestDescribed.wait(10s));
        host->setRemote(guestDescribed[0][0].value<PeerDescription>());
        QTRY_COMPARE_WITH_TIMEOUT(stepsLeft, 0, 20s);
        QTest::qWait(100); // for everything that is on its way

        stepsLeft = -1;
        guest->start();
        QTRY_VERIFY_WITH_TIMEOUT(!hostOpened.isEmpty() && !guestOpened.isEmpty(), 30s);
    }
};

QTEST_GUILESS_MAIN(TestBrokenHandshake)
#include "tst_broken_handshake.moc"
