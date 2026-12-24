// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/installed_engines.h"
#include "engine/update/release.h"

#include <QTest>

class TestRelease : public QObject
{
    Q_OBJECT

private slots:
    void readsNewest_data();
    void readsNewest();
    void readsFile_data();
    void readsFile();
    void refusesOtherAnswers();
    void comparesVersions();
    void knowsVersions();
    void linksToTheVersion();
};

namespace {

QByteArray entry(const char *tag, const char *flags = R"("draft":false,"prerelease":false)", const char *assets = "[]")
{
    return QByteArray(R"({"tag_name":")") + tag + "\"," + flags + ",\"assets\":" + assets + '}';
}

} // namespace

void TestRelease::readsNewest_data()
{
    QTest::addColumn<QByteArray>("list");
    QTest::addColumn<QString>("version");
    QTest::newRow("only one") << entry("sf_20") << "20";
    QTest::newRow("newest first") << entry("sf_20") + ',' + entry("sf_19") << "20";
    // An older version may get a correction afterwards.
    QTest::newRow("order does not matter") << entry("sf_19.1") + ',' + entry("sf_20") << "20";
    QTest::newRow("minor version") << entry("sf_19") + ',' + entry("sf_19.1") << "19.1";
    QTest::newRow("not by letters") << entry("sf_9") + ',' + entry("sf_10") << "10";
    QTest::newRow("preview") << entry("sf_21", R"("draft":false,"prerelease":true)") + ',' + entry("sf_20") << "20";
    QTest::newRow("draft") << entry("sf_21", R"("draft":true,"prerelease":false)") + ',' + entry("sf_20") << "20";
    QTest::newRow("unknown whether preview") << entry("sf_21", R"("draft":false)") + ',' + entry("sf_20") << "20";
    QTest::newRow("development build") << entry("stockfish-dev-20261224-3d0c5c22") + ',' + entry("sf_20") << "20";
    QTest::newRow("strange tags") << entry("sf_../../21") + ',' + entry("sf_21/x") + ',' + entry("sf_") + ',' + entry("sf_21-rc1") + ','
            + entry("21") + ",{},5,null," + entry("sf_20") << "20";
}

void TestRelease::readsNewest()
{
    QFETCH(QByteArray, list);
    const std::optional<Release> release = newestRelease('[' + list + ']', "file");
    QVERIFY(release);
    QTEST(release->version, "version");
}

void TestRelease::readsFile_data()
{
    const QByteArray sum(64, 'a');
    QTest::addColumn<QByteArray>("asset");
    QTest::addColumn<qint64>("size");
    QTest::addColumn<bool>("verifiable");
    QTest::newRow("complete") << QByteArray(R"({"name":"file","size":81388977,"digest":"sha256:)" + sum + "\"}") << qint64(81388977) << true;
    QTest::newRow("no digest") << QByteArray(R"({"name":"file","size":5})") << qint64(5) << false;
    QTest::newRow("null") << QByteArray(R"({"name":"file","size":5,"digest":null})") << qint64(5) << false;
    QTest::newRow("other method") << QByteArray(R"({"name":"file","size":5,"digest":"md5:)" + sum + "\"}") << qint64(5) << false;
    QTest::newRow("too short") << QByteArray(R"({"name":"file","size":5,"digest":"sha256:aaaa"})") << qint64(5) << false;
    QTest::newRow("not hexadecimal") << QByteArray(R"({"name":"file","size":5,"digest":"sha256:zz)" + sum.sliced(2) + "\"}") << qint64(5) << false;
    QTest::newRow("too long") << QByteArray(R"({"name":"file","size":5,"digest":"sha256: )" + sum + "\"}") << qint64(5) << false;
    QTest::newRow("other system") << QByteArray(R"({"name":"file2","size":5,"digest":"sha256:)" + sum + "\"}") << qint64(0) << false;
    QTest::newRow("negative size") << QByteArray(R"({"name":"file","size":-5,"digest":"sha256:)" + sum + "\"}") << qint64(0) << true;
}

void TestRelease::readsFile()
{
    QFETCH(QByteArray, asset);
    const std::optional<Release> release =
        newestRelease('[' + entry("sf_20", R"("draft":false,"prerelease":false)", '[' + asset + ']') + ']', "file");
    QVERIFY(release);
    QTEST(release->size, "size");
    QTEST(release->sha256.size() == 32, "verifiable");
}

void TestRelease::refusesOtherAnswers()
{
    for (const char *text : {"", "[]", "{}", "null", "<html>", "[", R"([{"tag_name":"sf_20"}])"})
        QVERIFY2(!newestRelease(text, "file"), text);
}

void TestRelease::comparesVersions()
{
    QVERIFY(isNewer("20", "19"));
    QVERIFY(isNewer("19.1", "19"));
    QVERIFY(isNewer("20", "19.1"));
    QVERIFY(isNewer("100", "99"));
    QVERIFY(!isNewer("19", "19"));
    QVERIFY(!isNewer("17.1", "19"));
}

void TestRelease::knowsVersions()
{
    for (const char *version : {"9", "19", "17.1", "17.1.2"})
        QVERIFY2(isEngineVersion(version), version);
    for (const char *text : {"", "0", "bundled", "lite", "..", ".", "19.", ".1", "19..1", "19/x", "19\n", "1.2.3.4", "-1", "٣", "download-12"})
        QVERIFY2(!isEngineVersion(text), text);
}

void TestRelease::linksToTheVersion()
{
    QCOMPARE(releaseNotes("20").toString(), "https://github.com/official-stockfish/Stockfish/releases/tag/sf_20");
    QCOMPARE(releaseSource("17.1").toString(), "https://github.com/official-stockfish/Stockfish/tree/sf_17.1");
    QCOMPARE(releaseLicense("20").toString(), "https://github.com/official-stockfish/Stockfish/blob/sf_20/Copying.txt");
}

QTEST_GUILESS_MAIN(TestRelease)
#include "tst_release.moc"
