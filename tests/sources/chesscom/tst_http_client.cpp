// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/http_client.h"
#include "tests/sources/test_server.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace std::chrono_literals;
using Code = SourceError::Code;

class TestHttpClient : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void sendsOneRequestAtATime();
    void sendsOnlyNameAndVersion();
    void confirmsCachedAnswers();
    void usesFreshAnswersWithoutAsking();
    void distrustsAnswersFromTheFuture();
    void doesNotStoreWithoutPermission();
    void reportsErrors_data();
    void reportsErrors();
    void waitsAfterTooManyRequests_data();
    void waitsAfterTooManyRequests();
    void givesUpAfterLongWait();
    void survivesAbsurdRetryAfter_data();
    void survivesAbsurdRetryAfter();
    void retriesAfterServerFailure();
    void timesOut();
    void reportsMissingConnection();
    void usesCacheWithoutConnection();
    void usesCacheIfServerFails();
    void doesNotStoreHalfAnswers();
    void limitsSize_data();
    void limitsSize();
    void followsRedirectsToSameServer();
    void refusesForeignRedirect_data();
    void refusesForeignRedirect();
    void refusesForeignServer_data();
    void refusesForeignServer();
    void cancels();
    void canBeDeletedInCallback();

private:
    std::unique_ptr<HttpClient> createClient() { return std::make_unique<HttpClient>(m_settings); }
    // Waits for the answer.
    HttpResult get(HttpClient &client, const QString &path = "/", const HttpClient::Caching &caching = {});

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<TestServer> m_server;
    HttpSettings m_settings;
};

void TestHttpClient::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_server = std::make_unique<TestServer>([](const TestRequest &) { return TestResponse{200, "content"}; });
    m_settings = {};
    m_settings.servers = {m_server->url()};
    m_settings.cacheFolder = m_folder->path();
    m_settings.timeout = 5s;
    m_settings.retryDelay = 1ms;
}

HttpResult TestHttpClient::get(HttpClient &client, const QString &path, const HttpClient::Caching &caching)
{
    std::optional<HttpResult> result;
    client.get(QUrl(m_server->url().toString() + path), caching, [&result](const HttpResult &r) { result = r; });
    if (!QTest::qWaitFor([&result] { return result.has_value(); }, 10s))
        qFatal("No answer");
    return *result;
}

void TestHttpClient::sendsOneRequestAtATime()
{
    const auto client = createClient();
    QStringList order;
    for (int i = 0; i < 5; ++i) {
        const QString path = QStringLiteral("/%1").arg(i);
        client->get(QUrl(m_server->url().toString() + path), {}, [&order, path](const HttpResult &) { order.append(path); });
    }
    QTRY_COMPARE(order.size(), 5);
    QCOMPARE(m_server->mostOpenRequests, 1);
    QCOMPARE(m_server->paths(), order);
}

void TestHttpClient::sendsOnlyNameAndVersion()
{
    QCoreApplication::setApplicationName("SchachAnalyse");
    QCoreApplication::setApplicationVersion("1.2.3");
    m_server->setHandler([](const TestRequest &) { return TestResponse{200, "content", {"Set-Cookie: a=b"}}; });
    const auto client = createClient();
    get(*client, "/1");
    get(*client, "/2");
    QCOMPARE(m_server->requests.last().headers.value("user-agent"), "SchachAnalyse/1.2.3");
    QVERIFY(!m_server->requests.last().headers.contains("cookie"));
}

void TestHttpClient::confirmsCachedAnswers()
{
    m_server->setHandler([](const TestRequest &request) {
        if (request.headers.value("if-none-match") == "\"tag\"")
            return TestResponse{304};
        return TestResponse{200, "content", {"ETag: \"tag\""}};
    });
    QCOMPARE(get(*createClient()).body, "content");
    const HttpResult second = get(*createClient());
    QCOMPARE(second.body, "content");
    QCOMPARE(second.status, 200);
    QVERIFY(!second.offline);
    QCOMPARE(m_server->requests.size(), 2);

    const auto client = createClient();
    client->forget(m_server->url().resolved(QUrl("/")));
    get(*client);
    QVERIFY(!m_server->requests.last().headers.contains("if-none-match"));
}

void TestHttpClient::usesFreshAnswersWithoutAsking()
{
    const auto client = createClient();
    get(*client);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QCOMPARE(get(*client, "/", {.freshSince = now.addSecs(-60)}).body, "content");
    QCOMPARE(m_server->requests.size(), 1);
    get(*client, "/", {.freshSince = now.addSecs(60)});
    QCOMPARE(m_server->requests.size(), 2);
}

void TestHttpClient::distrustsAnswersFromTheFuture()
{
    // The clock was wrong when the answer was stored.
    const QDateTime now = QDateTime::currentDateTimeUtc();
    ResponseCache(m_folder->path(), 1'000'000).store(m_server->url().resolved(QUrl("/")), {"old", {}, now.addYears(1)});
    QCOMPARE(get(*createClient(), "/", {.freshSince = now.addDays(-30)}).body, "content");
}

void TestHttpClient::doesNotStoreWithoutPermission()
{
    const auto client = createClient();
    get(*client, "/", {.enabled = false});
    QVERIFY(QDir(m_folder->path()).isEmpty());
}

void TestHttpClient::reportsErrors_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<int>("code");
    QTest::newRow("403") << 403 << int(Code::ServerFailure);
    QTest::newRow("404") << 404 << int(Code::ServerFailure);
    QTest::newRow("410") << 410 << int(Code::ServerFailure);
    QTest::newRow("500") << 500 << int(Code::ServerFailure);
    QTest::newRow("503") << 503 << int(Code::ServerFailure);
    QTest::newRow("204") << 204 << int(Code::InvalidResponse);
    QTest::newRow("304 without a cached answer") << 304 << int(Code::InvalidResponse);
}

void TestHttpClient::reportsErrors()
{
    QFETCH(int, status);
    m_server->setHandler([status](const TestRequest &) { return TestResponse{status}; });
    const HttpResult result = get(*createClient());
    QCOMPARE(result.status, status);
    QVERIFY(result.error);
    QTEST(int(result.error->code), "code");
}

void TestHttpClient::waitsAfterTooManyRequests_data()
{
    QTest::addColumn<QByteArray>("header");
    QTest::newRow("seconds") << QByteArray("Retry-After: 1");
    QTest::newRow("date") << QByteArray();
}

void TestHttpClient::waitsAfterTooManyRequests()
{
    QFETCH(QByteArray, header);
    if (header.isEmpty()) {
        const QDateTime time = QDateTime::currentDateTimeUtc().addSecs(2);
        header = "Retry-After: " + QLocale::c().toString(time, u"ddd, dd MMM yyyy hh:mm:ss 'GMT'").toLatin1();
    }
    int requests = 0;
    m_server->setHandler([&](const TestRequest &) {
        return ++requests == 1 ? TestResponse{429, {}, {header}} : TestResponse{200, "content"};
    });
    const auto client = createClient();
    const QSignalSpy waiting(client.get(), &HttpClient::waitingUntilChanged);
    QElapsedTimer timer;
    timer.start();
    QCOMPARE(get(*client).body, "content");
    QVERIFY(timer.elapsed() >= 900);
    QCOMPARE(waiting.size(), 2);
    QVERIFY(!client->waitingUntil().isValid());
}

void TestHttpClient::givesUpAfterLongWait()
{
    m_server->setHandler([](const TestRequest &) { return TestResponse{429, {}, {"Retry-After: 3600"}}; });
    const auto client = createClient();
    HttpResult result = get(*client);
    QCOMPARE(result.error->code, Code::RateLimited);
    QCOMPARE(result.error->retryAfterSeconds, 3600);
    // The next request must not bother the server either.
    result = get(*client, "/other");
    QCOMPARE(result.error->code, Code::RateLimited);
    QVERIFY(result.error->retryAfterSeconds > 3500);
    QCOMPARE(m_server->requests.size(), 1);
}

void TestHttpClient::survivesAbsurdRetryAfter_data()
{
    QTest::addColumn<QByteArray>("value");
    QTest::addColumn<int>("seconds");
    const int day = 24 * 60 * 60;
    QTest::newRow("largest number") << QByteArray("9223372036854775807") << day;
    QTest::newRow("larger than any number") << QByteArray("99999999999999999999999") << day;
    QTest::newRow("far date") << QByteArray("Fri, 31 Dec 9999 23:59:59 GMT") << day;
    // Useless values count like none.
    QTest::newRow("negative") << QByteArray("-5") << 1;
    QTest::newRow("text") << QByteArray("soon") << 1;
    QTest::newRow("empty") << QByteArray() << 1;
    QTest::newRow("past date") << QByteArray("Sat, 01 Jan 2000 00:00:00 GMT") << 0;
}

void TestHttpClient::survivesAbsurdRetryAfter()
{
    QFETCH(QByteArray, value);
    m_server->setHandler([value](const TestRequest &) { return TestResponse{429, {}, {"Retry-After: " + value}}; });
    const HttpResult result = get(*createClient());
    QCOMPARE(result.error->code, Code::RateLimited);
    QTEST(result.error->retryAfterSeconds, "seconds");
}

void TestHttpClient::retriesAfterServerFailure()
{
    int requests = 0;
    m_server->setHandler([&requests](const TestRequest &) {
        return ++requests < 3 ? TestResponse{502} : TestResponse{200, "content"};
    });
    QCOMPARE(get(*createClient()).body, "content");
    QCOMPARE(requests, 3);
}

void TestHttpClient::timesOut()
{
    m_server->setHandler([](const TestRequest &) { return TestResponse{.hangs = true}; });
    m_settings.timeout = 50ms;
    QCOMPARE(get(*createClient()).error->code, Code::TimedOut);
}

void TestHttpClient::reportsMissingConnection()
{
    m_server->stop();
    const HttpResult result = get(*createClient());
    QCOMPARE(result.status, 0);
    QCOMPARE(result.error->code, Code::NoConnection);
}

void TestHttpClient::usesCacheWithoutConnection()
{
    const auto client = createClient();
    get(*client);
    m_server->stop();
    const HttpResult result = get(*client);
    QVERIFY(!result.error);
    QCOMPARE(result.body, "content");
    QVERIFY(result.offline);

    m_server->start();
    QVERIFY(!get(*client).offline);
}

void TestHttpClient::usesCacheIfServerFails()
{
    const auto client = createClient();
    get(*client);
    m_server->setHandler([](const TestRequest &) { return TestResponse{500}; });
    const HttpResult result = get(*client);
    QCOMPARE(result.body, "content");
    QVERIFY(result.offline);
}

void TestHttpClient::doesNotStoreHalfAnswers()
{
    m_server->setHandler([](const TestRequest &) { return TestResponse{.body = "half", .breaksOff = true}; });
    const HttpResult result = get(*createClient());
    QVERIFY(result.error);
    QCOMPARE(result.error->code, Code::NoConnection);
    QVERIFY(QDir(m_folder->path()).isEmpty());
}

void TestHttpClient::limitsSize_data()
{
    QTest::addColumn<int>("size");
    QTest::addColumn<bool>("accepted");
    QTest::newRow("at the limit") << 100'000 << true;
    QTest::newRow("above") << 100'001 << false;
    QTest::newRow("far above") << 5'000'000 << false;
}

void TestHttpClient::limitsSize()
{
    QFETCH(int, size);
    m_settings.maxResponseBytes = 100'000;
    m_server->setHandler([size](const TestRequest &) { return TestResponse{200, QByteArray(size, 'a')}; });
    const HttpResult result = get(*createClient());
    QTEST(!result.error, "accepted");
    if (result.error)
        QCOMPARE(result.error->code, Code::ResponseTooLarge);
}

void TestHttpClient::followsRedirectsToSameServer()
{
    m_server->setHandler([](const TestRequest &request) {
        return request.path == "/new" ? TestResponse{200, "content"} : TestResponse{301, "moved", {"Location: /new"}};
    });
    QCOMPARE(get(*createClient(), "/old").body, "content");

    m_server->setHandler([](const TestRequest &) { return TestResponse{302, {}, {"Location: /again"}}; });
    QCOMPARE(get(*createClient(), "/loop").error->code, Code::InvalidResponse);
}

void TestHttpClient::refusesForeignRedirect_data()
{
    QTest::addColumn<QByteArray>("target"); // empty: another port of this machine
    QTest::newRow("other port") << QByteArray();
    QTest::newRow("other host") << QByteArray("https://example.org/");
    QTest::newRow("other scheme") << QByteArray("file:///etc/hosts");
    QTest::newRow("same host, other scheme") << QByteArray("https://127.0.0.1:%1/");
    QTest::newRow("misleading user") << QByteArray("http://127.0.0.1@example.org/");
}

void TestHttpClient::refusesForeignRedirect()
{
    QFETCH(QByteArray, target);
    TestServer foreign([](const TestRequest &) { return TestResponse{200, "foreign"}; });
    if (target.isEmpty())
        target = foreign.url().toEncoded();
    target.replace("%1", QByteArray::number(m_server->url().port()));
    m_server->setHandler([target](const TestRequest &) { return TestResponse{302, {}, {"Location: " + target}}; });
    const HttpResult result = get(*createClient());
    QVERIFY(result.error);
    QCOMPARE(result.error->code, Code::RedirectRefused);
    QVERIFY(foreign.requests.isEmpty());
}

void TestHttpClient::refusesForeignServer_data()
{
    QTest::addColumn<QString>("allowed");
    QTest::newRow("other host") << "https://api.chess.com";
    QTest::newRow("only encrypted") << "https://127.0.0.1:%1";
}

void TestHttpClient::refusesForeignServer()
{
    QFETCH(QString, allowed);
    m_settings.servers = {QUrl(allowed.replace("%1", QString::number(m_server->url().port())))};
    QVERIFY(get(*createClient()).error);
    QVERIFY(m_server->requests.isEmpty());
}

void TestHttpClient::cancels()
{
    m_server->setHandler([](const TestRequest &request) {
        return request.path == "/hangs" ? TestResponse{.hangs = true} : TestResponse{200, "content"};
    });
    const auto client = createClient();
    const auto refuse = [](const HttpResult &) { QFAIL("The request was canceled"); };
    const QString server = m_server->url().toString();
    const auto running = client->get(QUrl(server + "/hangs"), {}, refuse);
    const auto queued = client->get(QUrl(server + "/queued"), {}, refuse);
    QTRY_COMPARE(m_server->requests.size(), 1);
    client->cancel(queued);
    client->cancel(running);
    client->cancel(running);
    QCOMPARE(get(*client, "/next").body, "content");
    QCOMPARE(m_server->paths(), (QStringList{"/hangs", "/next"}));
}

void TestHttpClient::canBeDeletedInCallback()
{
    auto client = createClient();
    client->get(m_server->url().resolved(QUrl("/1")), {}, [&client](const HttpResult &) { client.reset(); });
    client->get(m_server->url().resolved(QUrl("/2")), {}, [](const HttpResult &) { QFAIL("deleted before"); });
    QTRY_VERIFY(!client);
    QTest::qWait(20);
    QCOMPARE(m_server->requests.size(), 1);
}

QTEST_GUILESS_MAIN(TestHttpClient)
#include "tst_http_client.moc"
