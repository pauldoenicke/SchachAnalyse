// SPDX-License-Identifier: GPL-3.0-or-later
#include "archive_builder.h"
#include "engine/update/archive.h"

#include <QBuffer>
#include <QTemporaryDir>
#include <QTest>

namespace {

using Code = UpdateError::Code;

const ArchiveEntry kProgram{"stockfish/stockfish-test", QByteArray(200'000, 'p') + "end"};
const ArchiveEntry kLicense{"stockfish/Copying.txt", "license"};

} // namespace

// Both formats, with contents that no release would have.
class TestArchive : public QObject
{
    Q_OBJECT

private slots:
    void init() { folder_ = std::make_unique<QTemporaryDir>(); }

    void extractsOnlyWantedFiles();
    void readsOtherVariantsOfTar();
    void refusesUnsafeEntries_data();
    void refusesUnsafeEntries();
    void refusesUnsafeTarHeaders_data();
    void refusesUnsafeTarHeaders();
    void refusesIncompleteArchives();
    void refusesDamagedArchives();
    void limitsTheSize();
    void neverReplacesFiles();
    void stopsWhenCancelled();
    void surprisesAreNoProblem();

private:
    std::optional<UpdateError> extract(QByteArray archive, const ArchiveLimits &limits = {1'000'000, 2'000'000}, bool cancel = false)
    {
        QBuffer buffer(&archive);
        buffer.open(QIODevice::ReadOnly);
        const std::atomic_bool cancelled = cancel;
        return extractFiles(buffer, {{"stockfish/stockfish-test", path("program")}, {"stockfish/Copying.txt", path("license")}}, limits, cancelled);
    }
    QString path(const QString &name) const { return folder_->filePath(name); }
    QByteArray content(const QString &name) const
    {
        QFile file(path(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    QStringList files() const { return QDir(folder_->path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden); }

    std::unique_ptr<QTemporaryDir> folder_;
};

void TestArchive::extractsOnlyWantedFiles()
{
    const QList<ArchiveEntry> entries{{"stockfish/", {}, '5'}, {"stockfish/src/main.cpp", "x"}, kProgram, {"stockfish/a..b", {}}, kLicense,
                                      {"stockfish/src/stockfish-test", "y"}};
    for (const QByteArray &archive : {tarGz(entries), zip(entries)}) {
        init();
        const std::optional<UpdateError> error = extract(archive);
        QVERIFY2(!error, qPrintable(error ? error->details : QString()));
        QCOMPARE(files(), QStringList({"license", "program"}));
        QCOMPARE(content("program"), kProgram.content);
        QCOMPARE(content("license"), kLicense.content);
    }
}

void TestArchive::readsOtherVariantsOfTar()
{
    // Comments, and names of any length, as other versions of tar write them
    const QByteArray longName = "stockfish/" + QByteArray(150, 'n');
    QVERIFY(!extract(tarGz({{"pax_global_header", "20 comment=1234567\n\n", 'g'}, {"././@LongLink", longName + '\0', 'L'}, {longName, "x"},
                            {"x", "28 path=stockfish/other.txt\n", 'x'}, {"stockfish/other", "x"}, {"./stockfish/Copying.txt", "license"},
                            kProgram})));
    QCOMPARE(content("license"), "license");
}

void TestArchive::refusesUnsafeEntries_data()
{
    QTest::addColumn<QByteArray>("name");
    QTest::addColumn<char>("type");
    QTest::addColumn<bool>("onlyTar");
    QTest::newRow("parent folder") << QByteArray("../evil") << '0' << false;
    QTest::newRow("parent folder inside") << QByteArray("stockfish/../../evil") << '0' << false;
    QTest::newRow("parent folder at the end") << QByteArray("stockfish/..") << '0' << false;
    QTest::newRow("absolute path") << QByteArray("/tmp/evil") << '0' << false;
    QTest::newRow("backslash") << QByteArray("stockfish\\..\\..\\evil") << '0' << false;
    QTest::newRow("drive") << QByteArray("C:evil") << '0' << false;
    QTest::newRow("symbolic link") << QByteArray("stockfish/link") << '2' << false;
    QTest::newRow("program as symbolic link") << kProgram.name << '2' << false;
    QTest::newRow("hard link") << QByteArray("stockfish/link") << '1' << true;
    QTest::newRow("device") << QByteArray("stockfish/device") << '3' << false;
    QTest::newRow("pipe") << QByteArray("stockfish/pipe") << '6' << true;
    QTest::newRow("second program") << kProgram.name << '0' << false;
}

void TestArchive::refusesUnsafeEntries()
{
    QFETCH(QByteArray, name);
    QFETCH(char, type);
    QFETCH(bool, onlyTar);
    const ArchiveEntry bad{name, "bad", type, "/etc/passwd"};
    for (const QList<ArchiveEntry> &entries : {QList{bad, kProgram, kLicense}, QList{kProgram, kLicense, bad}}) {
        for (const QByteArray &archive : {tarGz(entries), onlyTar ? QByteArray() : zip(entries)}) {
            if (archive.isEmpty())
                continue;
            init();
            const std::optional<UpdateError> error = extract(archive);
            QVERIFY(error);
            QCOMPARE(error->code, Code::UnsafeArchive);
        }
    }
}

void TestArchive::refusesUnsafeTarHeaders_data()
{
    QTest::addColumn<ArchiveEntry>("extension");
    QTest::newRow("path") << ArchiveEntry{"x", "20 path=../../evil\n\n", 'x'};
    QTest::newRow("long name") << ArchiveEntry{"././@LongLink", "../evil", 'L'};
    QTest::newRow("long link") << ArchiveEntry{"././@LongLink", "../evil", 'K'};
    QTest::newRow("link") << ArchiveEntry{"x", "21 linkpath=/etc/abc\n", 'x'};
    QTest::newRow("size") << ArchiveEntry{"x", "12 size=100\n", 'x'};
    QTest::newRow("sparse") << ArchiveEntry{"x", "22 GNU.sparse.major=1\n", 'x'};
    QTest::newRow("path for all") << ArchiveEntry{"x", "18 path=stockfish\n", 'g'};
}

void TestArchive::refusesUnsafeTarHeaders()
{
    QFETCH(ArchiveEntry, extension);
    const std::optional<UpdateError> error = extract(tarGz({extension, kProgram, kLicense}));
    QVERIFY(error);
    QCOMPARE(error->code, Code::UnsafeArchive);
}

void TestArchive::refusesIncompleteArchives()
{
    for (const QList<ArchiveEntry> &entries : {QList{kProgram}, QList{kLicense}, QList{kLicense, ArchiveEntry{kProgram.name, {}}},
                                               QList{kLicense, ArchiveEntry{"stockfish/stockfish-other", "x"}},
                                               QList{kLicense, ArchiveEntry{kProgram.name + '/', {}, '5'}}}) {
        for (const QByteArray &archive : {tarGz(entries), zip(entries)}) {
            init();
            const std::optional<UpdateError> error = extract(archive);
            QVERIFY(error);
            QCOMPARE(error->code, Code::DamagedArchive);
        }
    }
}

void TestArchive::refusesDamagedArchives()
{
    const QList<ArchiveEntry> entries{kProgram, kLicense};
    const QByteArray tarArchive = tarGz(entries);
    const QByteArray zipArchive = zip(entries);
    QByteArray wrongChecksum = tar(entries);
    wrongChecksum[0] = 'S';
    const QByteArray binarySize = tar({ArchiveEntry{"stockfish/x", "x"}, kProgram, kLicense}).replace(124, 1, "\x80");
    for (const QByteArray &archive : {QByteArray(), QByteArray("P"), QByteArray("PK"), QByteArray("<html>Not found</html>"),
                                      tarArchive.first(tarArchive.size() / 2), zipArchive.first(zipArchive.size() / 2), tarArchive.first(5),
                                      gzip("too short"), gzip(wrongChecksum), gzip(binarySize), gzip(tar(entries).first(700)),
                                      tarGz({ArchiveEntry{"x", "999 path=x\n", 'x'}, kProgram, kLicense}),
                                      tarGz({ArchiveEntry{"x", "nonsense", 'x'}, kProgram, kLicense}),
                                      tarGz({ArchiveEntry{"x", QByteArray(100'000, 'x'), 'x'}, kProgram, kLicense})}) {
        init();
        const std::optional<UpdateError> error = extract(archive);
        QVERIFY(error);
        QCOMPARE(error->code, Code::DamagedArchive);
    }
    // Only the checksum in the ZIP file tells that something is wrong.
    QByteArray changed = zipArchive;
    changed.replace(14, 4, "abcd").replace(changed.indexOf("PK\x01\x02") + 16, 4, "abcd");
    init();
    QVERIFY(extract(changed));
}

void TestArchive::limitsTheSize()
{
    const ArchiveEntry huge{"stockfish/zeros", QByteArray(3'000'000, 0)}; // tiny when compressed
    for (const QByteArray &archive : {tarGz({kProgram, kLicense, huge}), zip({kProgram, kLicense, huge})}) {
        init();
        const std::optional<UpdateError> error = extract(archive);
        QVERIFY(error);
        QCOMPARE(error->code, Code::TooLarge);
    }
    for (const QByteArray &archive : {tarGz({kProgram, kLicense}), zip({kProgram, kLicense})}) {
        init();
        const std::optional<UpdateError> error = extract(archive, {100'000, 2'000'000});
        QVERIFY(error);
        QCOMPARE(error->code, Code::TooLarge);
        QVERIFY(content("program").size() <= 100'000);
    }
}

void TestArchive::neverReplacesFiles()
{
    QFile victim(path("victim"));
    QVERIFY(victim.open(QIODevice::WriteOnly));
    victim.write("precious");
    victim.close();
    QVERIFY(QFile::link(path("victim"), path("program")));
    const std::optional<UpdateError> error = extract(tarGz({kProgram, kLicense}));
    QVERIFY(error);
    QCOMPARE(error->code, Code::CannotWrite);
    QCOMPARE(content("victim"), "precious");
}

void TestArchive::stopsWhenCancelled()
{
    QVERIFY(extract(tarGz({kProgram, kLicense}), {1'000'000, 2'000'000}, true));
    QVERIFY(content("program").isEmpty());
    init();
    QVERIFY(extract(zip({kProgram, kLicense}), {1'000'000, 2'000'000}, true));
    QVERIFY(content("program").isEmpty());
}

// Random changes with a fixed seed: whatever comes in, only the two files are ever written.
void TestArchive::surprisesAreNoProblem()
{
    const QList<ArchiveEntry> entries{{"stockfish/", {}, '5'}, {kProgram.name, QByteArray(3000, 'p')}, kLicense};
    const QByteArray plain = tar(entries);
    const QByteArray zipArchive = zip(entries);
    const QByteArray packed = gzip(plain);
    quint32 random = 12345;
    const auto next = [&random](qsizetype limit) {
        random = random * 1664525 + 1013904223;
        return static_cast<qsizetype>((random >> 8) % static_cast<quint32>(limit));
    };
    for (int round = 0; round < 1500; ++round) {
        QByteArray archive = round % 3 == 0 ? plain : round % 3 == 1 ? zipArchive : packed;
        for (int change = 0; change < 1 + round % 4; ++change)
            archive[next(archive.size())] = static_cast<char>(next(256));
        if (round % 7 == 0)
            archive.truncate(next(archive.size()));
        init();
        extract(round % 3 == 0 ? gzip(archive) : archive);
        for (const QString &file : files())
            QVERIFY(file == "program" || file == "license");
    }
}

QTEST_GUILESS_MAIN(TestArchive)
#include "tst_archive.moc"
