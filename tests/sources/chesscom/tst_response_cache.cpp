// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/response_cache.h"

#include <QDirIterator>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTest>

namespace {

QUrl address(int number)
{
    return QUrl(QStringLiteral("https://api.chess.com/%1").arg(number));
}

QFileInfoList files(const QString &folder)
{
    return QDir(folder).entryInfoList(QDir::Files);
}

} // namespace

class TestResponseCache : public QObject
{
    Q_OBJECT

private slots:
    void storesResponses();
    void ignoresDamagedFiles();
    void staysBelowTheLimit();
    void worksWithoutFolder();
};

void TestResponseCache::storesResponses()
{
    const QTemporaryDir folder;
    const QDateTime time = QDateTime::currentDateTimeUtc();
    ResponseCache(folder.path(), 100'000).store(address(1), {"content", "\"tag\"", time});

    ResponseCache cache(folder.path(), 100'000);
    QVERIFY(!cache.find(address(2)));
    const std::optional<CachedResponse> found = cache.find(address(1));
    QVERIFY(found);
    QCOMPARE(found->body, "content");
    QCOMPARE(found->etag, "\"tag\"");
    QCOMPARE(found->confirmed, time);
    cache.remove(address(1));
    QVERIFY(!cache.find(address(1)));
}

void TestResponseCache::ignoresDamagedFiles()
{
    const QTemporaryDir folder;
    ResponseCache cache(folder.path(), 100'000);
    for (const char *content : {"", "rubbish", "a much longer text that is not a response either"}) {
        cache.store(address(1), {"content", "\"tag\"", QDateTime::currentDateTimeUtc()});
        QFile file(files(folder.path()).first().filePath());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        file.close();
        QVERIFY(!cache.find(address(1)));
    }
    cache.store(address(1), {"content", "\"tag\"", QDateTime::currentDateTimeUtc()});
    QFile file(files(folder.path()).first().filePath());
    QVERIFY(file.resize(file.size() - 5));
    QVERIFY(!cache.find(address(1)));
}

void TestResponseCache::staysBelowTheLimit()
{
    const QTemporaryDir folder;
    ResponseCache cache(folder.path(), 35'000);
    QByteArray body(10'000, Qt::Uninitialized); // Random data cannot be compressed.
    for (char &byte : body)
        byte = char(QRandomGenerator::global()->bounded(256));
    for (int i = 0; i < 3; ++i) {
        cache.store(address(i), {body, {}, QDateTime::currentDateTimeUtc()});
        QTest::qWait(5); // The order depends on the time of the files.
    }
    QVERIFY(cache.find(address(0))); // used last
    QTest::qWait(5);
    cache.store(address(3), {body, {}, QDateTime::currentDateTimeUtc()});
    QVERIFY(cache.find(address(0)));
    QVERIFY(!cache.find(address(1)));
    QVERIFY(cache.find(address(2)));
    QVERIFY(cache.find(address(3)));
}

void TestResponseCache::worksWithoutFolder()
{
    ResponseCache cache({}, 100'000);
    cache.store(address(1), {"content", {}, QDateTime::currentDateTimeUtc()});
    QVERIFY(!cache.find(address(1)));
}

QTEST_GUILESS_MAIN(TestResponseCache)
#include "tst_response_cache.moc"
