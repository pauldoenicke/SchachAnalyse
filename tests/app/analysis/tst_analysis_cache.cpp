// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/analysis_cache.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace std::chrono_literals;

namespace {

const Analysis kAnalysis{
    .depth = 16,
    .selectiveDepth = 24,
    .variations = {{Centipawns{-35}, {"e2e4", "e7e5"}}, {Mate{3, false}, {"g2g4"}}},
    .nodes = 5'000'000'000,
    .nodesPerSecond = 1'000'000,
};

QByteArray keyOf(const QString &fen)
{
    return AnalysisCache::key({"Stockfish", "19"}, {.depth = 16}, 2, {.fen = fen});
}

} // namespace

class TestAnalysisCache : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void keepsResults();
    void separatesSettings();
    void survivesDamage_data();
    void survivesDamage();
    void dropsOldResults();
    void ignoresForeignFile();

private:
    std::unique_ptr<QTemporaryDir> folder_;
    QString file_;
};

void TestAnalysisCache::init()
{
    folder_ = std::make_unique<QTemporaryDir>();
    file_ = folder_->filePath("new/analysis.cache");
}

void TestAnalysisCache::keepsResults()
{
    AnalysisCache(file_, 10'000).store(keyOf("a"), kAnalysis);
    AnalysisCache cache(file_, 10'000);
    const std::optional<Analysis> found = cache.find(keyOf("a"));
    QVERIFY(found);
    QCOMPARE(found->depth, 16);
    QCOMPARE(found->selectiveDepth, 24);
    QCOMPARE(found->nodes, 5'000'000'000);
    QCOMPARE(found->variations.size(), 2);
    QVERIFY(found->variations.at(0).score == Score(Centipawns{-35}));
    QCOMPARE(found->variations.at(0).moves, QStringList({"e2e4", "e7e5"}));
    QVERIFY(found->variations.at(1).score == Score(Mate{3, false}));
    QVERIFY(!cache.find(keyOf("b")));
}

void TestAnalysisCache::separatesSettings()
{
    const auto key = AnalysisCache::key({"Stockfish", "19"}, {.depth = 16, .time = 1s}, 2, {});
    QVERIFY(key != AnalysisCache::key({"Stockfish", "20"}, {.depth = 16, .time = 1s}, 2, {}));
    QVERIFY(key != AnalysisCache::key({"Stockfish", "19"}, {.depth = 17, .time = 1s}, 2, {}));
    QVERIFY(key != AnalysisCache::key({"Stockfish", "19"}, {.depth = 16, .time = 2s}, 2, {}));
    QVERIFY(key != AnalysisCache::key({"Stockfish", "19"}, {.depth = 16, .time = 1s, .nodes = 1000}, 2, {}));
    QVERIFY(key != AnalysisCache::key({"Stockfish", "19"}, {.depth = 16, .time = 1s}, 3, {}));
    QVERIFY(key != AnalysisCache::key({"Stockfish", "19"}, {.depth = 16, .time = 1s}, 2, {.moves = {"e2e4"}}));
}

void TestAnalysisCache::survivesDamage_data()
{
    QTest::addColumn<int>("position"); // from the end
    QTest::addColumn<bool>("cut");
    QTest::newRow("cut off") << 10 << true;
    QTest::newRow("changed content") << 10 << false;
    QTest::newRow("changed checksum") << 1 << false;
}

void TestAnalysisCache::survivesDamage()
{
    QFETCH(int, position);
    QFETCH(bool, cut);
    {
        AnalysisCache cache(file_, 10'000);
        cache.store(keyOf("a"), kAnalysis);
        cache.store(keyOf("b"), kAnalysis);
    }
    QFile file(file_);
    QVERIFY(file.open(QIODevice::ReadWrite));
    if (cut) {
        QVERIFY(file.resize(file.size() - position));
    } else {
        QVERIFY(file.seek(file.size() - position));
        QCOMPARE(file.write("\xa7"), 1);
    }
    file.close();

    AnalysisCache cache(file_, 10'000);
    QVERIFY(cache.find(keyOf("a")));
    QVERIFY(!cache.find(keyOf("b")));
    // New results must be readable again although they come after the damage.
    cache.store(keyOf("c"), kAnalysis);
    AnalysisCache next(file_, 10'000);
    QVERIFY(next.find(keyOf("a")));
    QVERIFY(next.find(keyOf("c")));
}

void TestAnalysisCache::dropsOldResults()
{
    AnalysisCache cache(file_, 2'000);
    for (int i = 0; i < 100; ++i) {
        cache.store(keyOf(QString::number(i)), kAnalysis);
        QVERIFY(QFileInfo(file_).size() <= 2'000 + 4);
    }
    AnalysisCache next(file_, 2'000);
    QVERIFY(!next.find(keyOf("0")));
    QVERIFY(next.find(keyOf("99")));

    // Also in memory only
    AnalysisCache memory({}, 2'000);
    for (int i = 0; i < 100; ++i)
        memory.store(keyOf(QString::number(i)), kAnalysis);
    QVERIFY(!memory.find(keyOf("0")));
    QVERIFY(memory.find(keyOf("99")));
}

void TestAnalysisCache::ignoresForeignFile()
{
    file_ = folder_->filePath("foreign");
    for (const QByteArray &content : {QByteArray(), QByteArray("abc"), QByteArray("something else entirely"),
                                      QByteArray(100'000, '\xff')}) {
        QFile file(file_);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
        file.close();
        AnalysisCache cache(file_, 10'000);
        QVERIFY(!cache.find(keyOf("a")));
        cache.store(keyOf("a"), kAnalysis);
        QVERIFY(AnalysisCache(file_, 10'000).find(keyOf("a")));
    }
}

QTEST_GUILESS_MAIN(TestAnalysisCache)
#include "tst_analysis_cache.moc"
