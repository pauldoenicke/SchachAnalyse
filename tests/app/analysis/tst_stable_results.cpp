// SPDX-License-Identifier: GPL-3.0-or-later
// The same game always gets the same classes, scores and accuracy with the real Stockfish, no matter how many
// engines search, in which order and how busy the device is.
#include "analysis_setup.h"

#include <QSettings>
#include <QStandardPaths>
#include <QThread>

#include <atomic>
#include <thread>

namespace {

// The Opera Game from 12. O-O-O on, with moves whose classes used to change from run to run
const QByteArray kGame(R"([SetUp "1"]
[FEN "r3kb1r/p2nqppp/5n2/1B2p1B1/4P3/1Q6/PPP2PPP/R3K2R w KQkq - 1 12"]

12. O-O-O Rd8 13. Rxd7 Rxd7 14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8# 1-0)");

// Everything that the analysis says about the game
QStringList resultsOf(AnalysisSetup &setup)
{
    QStringList results{QString::number(setup.analysis.whiteAccuracy(), 'g', 17), QString::number(setup.analysis.blackAccuracy(), 'g', 17)};
    for (int row = 0; row < setup.analysis.positionCount(); ++row) {
        const MoveEvaluation move = setup.move(row);
        results << QStringList{QString::number(move.moveClass), QString::number(move.loss, 'g', 17), QString::number(move.accuracy, 'g', 17),
                               QString::number(move.whitePoints, 'g', 17), move.scoreText, move.bestMove}.join(' ');
    }
    return results;
}

// Keeps every processor busy with something else.
class Load
{
public:
    Load()
    {
        for (int i = 0; i < QThread::idealThreadCount(); ++i)
            threads_.emplace_back([this] { while (!ends_) { } });
    }
    ~Load()
    {
        ends_ = true;
        for (std::thread &thread : threads_)
            thread.join();
    }

private:
    std::atomic<bool> ends_ = false;
    std::vector<std::thread> threads_;
};

} // namespace

class TestStableResults : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init() { QSettings().clear(); }

    void severalEnginesUnderLoad();
    void otherOrder();
    void interruptedByOtherSearches();

private:
    // Without a cache, so that every run searches again
    static void prepare(AnalysisSetup &setup, int engines)
    {
        setup.useEngines(engines);
        setup.analysis.setLevel(GameAnalysis::Fast);
        setup.session.setGame(gameFromPgn(kGame));
    }

    QStringList expected_;
};

void TestStableResults::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    AnalysisSetup setup(STOCKFISH_PROGRAM);
    prepare(setup, 1);
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished, 60'000));
    expected_ = resultsOf(setup);
    QVERIFY(setup.analysis.whiteAccuracy() > setup.analysis.blackAccuracy());
}

void TestStableResults::severalEnginesUnderLoad()
{
    AnalysisSetup setup(STOCKFISH_PROGRAM);
    prepare(setup, 4);
    const Load load;
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished, 60'000));
    QCOMPARE(setup.starts, 4);
    QCOMPARE(resultsOf(setup), expected_);
}

// The position on the board goes first, so this leads from the start to the end.
void TestStableResults::otherOrder()
{
    AnalysisSetup setup(STOCKFISH_PROGRAM);
    prepare(setup, 1);
    QList<int> order;
    connect(setup.analysis.moves(), &QAbstractItemModel::dataChanged, &setup.analysis, [&](const QModelIndex &first) {
        if (first.row() == setup.analysis.positionCount() - 1)
            return; // Checkmate, known without an engine
        order << first.row();
        setup.session.goTo(first.row() + 1);
    });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished, 60'000));
    QCOMPARE(order, QList({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}));
    QCOMPARE(resultsOf(setup), expected_);
}

// Pauses, moves that are tried out and more variations use the same engine with other settings.
void TestStableResults::interruptedByOtherSearches()
{
    AnalysisSetup setup(STOCKFISH_PROGRAM);
    prepare(setup, 2);
    setup.settings.setLineCount(3);
    setup.analysis.setFollowsBoard(true);
    int pauses = 0;
    connect(setup.analysis.moves(), &QAbstractItemModel::dataChanged, &setup.analysis, [&] {
        const int count = setup.analysis.evaluatedCount();
        setup.session.goTo(count / 2);
        if (count % 2 == 0)
            setup.session.exploreLine({"a2a3"});
        // Several results may have arrived since the signal.
        if (setup.analysis.state() == GameAnalysis::Running && pauses < 2 && count >= (pauses == 0 ? 4 : 7)) {
            ++pauses;
            setup.analysis.pause();
        }
    }, Qt::QueuedConnection);
    setup.analysis.start();
    while (setup.analysis.state() != GameAnalysis::Finished) {
        QVERIFY(QTest::qWaitFor([&] { return setup.analysis.state() != GameAnalysis::Running; }, 60'000));
        QTest::qWait(20);
        if (setup.analysis.state() == GameAnalysis::Paused)
            setup.analysis.start();
    }
    QCOMPARE(pauses, 2);
    QCOMPARE(resultsOf(setup), expected_);
}

QTEST_GUILESS_MAIN(TestStableResults)
#include "tst_stable_results.moc"
