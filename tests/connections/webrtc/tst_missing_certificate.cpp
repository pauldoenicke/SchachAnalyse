// SPDX-License-Identifier: GPL-3.0-or-later
// libdatachannel with Mbed TLS lets a guest in that shows no certificate. This test replaces a function of Mbed TLS
// when it is linked, so that the guest forgets its certificate.
#include "connections/webrtc/create_link.h"

#include <QSignalSpy>
#include <QTest>

#include <mbedtls/ssl.h>

#include <atomic>

using namespace connections;
using namespace std::chrono_literals;

namespace {

std::atomic<bool> hasCertificate = true;
std::atomic<int> attemptsWithout = 0;

} // namespace

extern "C" {

int __real_mbedtls_ssl_conf_own_cert(mbedtls_ssl_config *, mbedtls_x509_crt *, mbedtls_pk_context *);

int __wrap_mbedtls_ssl_conf_own_cert(mbedtls_ssl_config *config, mbedtls_x509_crt *certificate,
                                     mbedtls_pk_context *key)
{
    // The guest is always the client.
    if (!hasCertificate && mbedtls_ssl_conf_get_endpoint(config) == MBEDTLS_SSL_IS_CLIENT) {
        ++attemptsWithout;
        return 0;
    }
    return __real_mbedtls_ssl_conf_own_cert(config, certificate, key);
}

} // extern "C"

class TestMissingCertificate : public QObject
{
    Q_OBJECT

private slots:
    void guestWithoutCertificateStaysOutside()
    {
        const WebRtcSettings settings{.stunHost = {}, .onlyAddress = QStringLiteral("127.0.0.1")};
        const std::unique_ptr<Link> host = createWebRtcLink(Side::Host, settings);
        const std::unique_ptr<Link> guest = createWebRtcLink(Side::Guest, settings);
        QSignalSpy hostDescribed(host.get(), &Link::described);
        QSignalSpy guestDescribed(guest.get(), &Link::described);
        QSignalSpy hostOpened(host.get(), &Link::opened);
        QSignalSpy atHost(host.get(), &Link::received);
        QSignalSpy atGuest(guest.get(), &Link::received);
        connect(guest.get(), &Link::opened, this, [&] { guest->send("let me in"); });
        connect(host.get(), &Link::opened, this, [&] { host->send("secret"); });
        // As GuestPairing does
        connect(guest.get(), &Link::closed, this, [&] { guest->start(); });

        hasCertificate = false;
        host->start();
        QVERIFY(hostDescribed.wait(10s));
        guest->setRemote(hostDescribed[0][0].value<PeerDescription>());
        guest->start();
        QVERIFY(guestDescribed.wait(10s));
        host->setRemote(guestDescribed[0][0].value<PeerDescription>());
        // The second one begins after the first one is over.
        QTRY_VERIFY_WITH_TIMEOUT(attemptsWithout >= 2 || !hostOpened.isEmpty(), 60s);
        QCOMPARE(hostOpened.size(), 0);
        QCOMPARE(atHost.size(), 0);
        QCOMPARE(atGuest.size(), 0);

        // The right one still gets in.
        hasCertificate = true;
        guest->start();
        QTRY_COMPARE_WITH_TIMEOUT(hostOpened.size(), 1, 60s);
        QTRY_COMPARE_WITH_TIMEOUT(atGuest.size(), 1, 10s);
    }
};

QTEST_GUILESS_MAIN(TestMissingCertificate)
#include "tst_missing_certificate.moc"
