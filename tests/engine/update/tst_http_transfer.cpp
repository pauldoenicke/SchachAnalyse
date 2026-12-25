// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/http_transfer.h"
#include "tests/sources/test_server.h"

#include <QBuffer>
#include <QFile>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using Code = UpdateError::Code;

// Which servers a download may come from, and how well they have to prove who they are.
class TestHttpTransfer : public QObject
{
    Q_OBJECT

private slots:
    void onlyEncryptedIfTheServerIs();
    void onlyEncryptedAfterARedirect();
    void refusesUntrustedCertificates();

private:
    // Empty if it succeeded
    std::optional<UpdateError> get(const QUrl &url, const QList<QUrl> &servers)
    {
        HttpTransfer transfer(std::chrono::seconds(10));
        QSignalSpy finished(&transfer, &HttpTransfer::finished);
        body_.close();
        body_.setData({});
        body_.open(QIODevice::WriteOnly);
        transfer.get(url, servers, &body_, 1000);
        if (!finished.wait(20'000))
            qFatal("The transfer does not end.");
        return finished.constFirst().constFirst().value<std::optional<UpdateError>>();
    }

    QBuffer body_;
};

namespace {

// Same name and port, but https
QUrl encrypted(QUrl url)
{
    url.setScheme("https");
    return url;
}

} // namespace

void TestHttpTransfer::onlyEncryptedIfTheServerIs()
{
    TestServer server([](const TestRequest &) { return TestResponse{.body = "content"}; });
    const std::optional<UpdateError> error = get(server.url(), {encrypted(server.url())});
    QVERIFY(error);
    QCOMPARE(error->code, Code::RedirectRefused);
    QVERIFY(server.requests.isEmpty());

    // Exactly the known address works.
    QVERIFY(!get(server.url(), {server.url()}));
    QCOMPARE(body_.data(), "content");
}

void TestHttpTransfer::onlyEncryptedAfterARedirect()
{
    TestServer storage([](const TestRequest &) { return TestResponse{.body = "content"}; });
    TestServer site([&](const TestRequest &) { return TestResponse{.status = 302, .headers = {"Location: " + storage.url().toEncoded()}}; });
    const std::optional<UpdateError> error = get(site.url(), {site.url(), encrypted(storage.url())});
    QVERIFY(error);
    QCOMPARE(error->code, Code::RedirectRefused);
    QVERIFY(storage.requests.isEmpty());
    QVERIFY(!get(site.url(), {site.url(), storage.url()}));
}

void TestHttpTransfer::refusesUntrustedCertificates()
{
    // Made for this run only, because a key has no place in the repository.
    const QTemporaryDir folder;
    const QString key = folder.filePath("key.pem");
    const QString certificate = folder.filePath("certificate.pem");
    const QString program = QStandardPaths::findExecutable("openssl");
    if (program.isEmpty())
        QSKIP("Needs the program openssl to create a certificate");
    QCOMPARE(QProcess::execute(program, {"req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=127.0.0.1", "-addext",
                                         "subjectAltName=IP:127.0.0.1", "-addext", "extendedKeyUsage=serverAuth", "-keyout", key, "-out", certificate}), 0);
    QFile keyFile(key);
    QVERIFY(keyFile.open(QIODevice::ReadOnly));
    const QList<QSslCertificate> certificates = QSslCertificate::fromPath(certificate);
    QCOMPARE(certificates.size(), 1);

    QSslConfiguration own = QSslConfiguration::defaultConfiguration();
    own.setLocalCertificate(certificates.constFirst());
    own.setPrivateKey(QSslKey(&keyFile, QSsl::Rsa));
    QSslServer server;
    server.setSslConfiguration(own);
    QByteArray received;
    connect(&server, &QTcpServer::pendingConnectionAvailable, this, [&] {
        QTcpSocket *socket = server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, socket, [&received, socket] {
            received += socket->readAll();
            socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 7\r\n\r\ncontent");
            socket->disconnectFromHost();
        });
    });
    QVERIFY(server.listen(QHostAddress::LocalHost));
    const QUrl url(QStringLiteral("https://127.0.0.1:%1").arg(server.serverPort()));

    const std::optional<UpdateError> error = get(url, {url});
    QVERIFY(error);
    QCOMPARE(error->code, Code::InsecureConnection);
    QVERIFY(received.isEmpty());

    // As soon as the certificate is trusted, everything works. So nothing else was wrong before.
    const QSslConfiguration usual = QSslConfiguration::defaultConfiguration();
    const auto restore = qScopeGuard([&usual] { QSslConfiguration::setDefaultConfiguration(usual); });
    QSslConfiguration trusting = usual;
    trusting.addCaCertificates(certificates);
    QSslConfiguration::setDefaultConfiguration(trusting);
    QVERIFY(!get(url, {url}));
    QCOMPARE(body_.data(), "content");
    QVERIFY(received.startsWith("GET "));
}

QTEST_GUILESS_MAIN(TestHttpTransfer)
#include "tst_http_transfer.moc"
