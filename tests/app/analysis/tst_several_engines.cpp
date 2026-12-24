// SPDX-License-Identifier: GPL-3.0-or-later
// The analysis of a game with several engines at the same time, each of which can fail.
#include "analysis_setup.h"
#include "child_processes.h"

#include <QElapsedTimer>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QThread>

namespace {

const QByteArray kGame("1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6 8. c3 O-O 1-0"); // 17 positions
constexpr int kPositions = 17;

bool childrenBecome(int count)
{
    return childProcesses() < 0 || QTest::qWaitFor([&] { return childProcesses() == count; }, 5000);
}

} // namespace

class TestSeveralEngines : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void init() { QSettings().clear(); }
    void cleanup() { QVERIFY(childrenBecome(0)); }

    void followsThreadsAndMemory();
    void searchesSeveralPositions();
    void startsOneForAKnownGame();
    void startsNoneForALongKnownGame();
    void repeatsOnlyWhatCrashed();
    void goesOnWithFewer();
    void doesNotRepeatLostEngines();
    void givesUpIfNoneWorks();
    void pausesAndContinues();
    void changesTheNumber();
    void newGameEndsOldSearches();
    void boardGetsWhatIsLeft();
    void triedMovesDoNotChangeTheGame();
    void lockEndsAll();
    void neverWaitsForHangingEngines_data();
    void neverWaitsForHangingEngines();
    void quittingEndsAll();
    void quittingWaitsForAllTogether();
    void expectsTheTime();
    void announcesTheExpectedTime();
};

void TestSeveralEngines::followsThreadsAndMemory()
{
    AnalysisSetup setup(TEST_ENGINE);
    const auto engines = [&](int threads, int memory) {
        setup.settings.setThreads(threads);
        setup.settings.setMemory(memory);
        return setup.settings.gameEngines();
    };
    QCOMPARE(engines(1, 2048), 1);
    QCOMPARE(engines(4, 128), 4);
    QCOMPARE(engines(8, 64), 4);
    QCOMPARE(engines(16, 16), 1);
}

void TestSeveralEngines::searchesSeveralPositions()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    QSet<int> busy;
    connect(&setup.analyzers, &AnalyzerPool::finished, &setup.analysis, [&](const Analysis &, int engine) { busy << engine; });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.starts, 4);
    QCOMPARE(setup.analysis.evaluatedCount(), kPositions);
    QVERIFY(busy.size() > 1);
    // The others only cost memory from now on.
    QVERIFY(childrenBecome(1));
}

void TestSeveralEngines::startsOneForAKnownGame()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    setup.analyzers.discardEngines();
    setup.starts = 0;
    setup.session.setGame(gameFromPgn(kGame));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.starts, 1);
}

// The first engine still runs since the last analysis.
void TestSeveralEngines::startsNoneForALongKnownGame()
{
    QByteArray moves;
    for (int i = 0; i < 75; ++i)
        moves += i % 2 == 0 ? " Nf3 Nf6" : " Ng1 Ng8";
    AnalysisSetup setup(TEST_ENGINE);
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(moves + " 1/2-1/2"));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.evaluatedCount(), 151);
    setup.starts = 0;
    // Too slow to take over everything in one turn of the event loop
    connect(setup.analysis.moves(), &QAbstractItemModel::dataChanged, &setup.analysis, [] { QThread::msleep(1); });
    setup.session.setGame(gameFromPgn(moves + " 1/2-1/2"));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.evaluatedCount(), 151);
    QCOMPARE(setup.starts, 0);
}

void TestSeveralEngines::repeatsOnlyWhatCrashed()
{
    AnalysisSetup *current = nullptr;
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(current->starts == 3 ? "crashes" : ""); });
    current = &setup;
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    QSignalSpy results(&setup.analyzers, &AnalyzerPool::finished);
    QSignalSpy failures(&setup.analyzers, &AnalyzerPool::failed);
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.starts, 5);
    QCOMPARE(setup.analysis.evaluatedCount(), kPositions);
    QCOMPARE(results.size(), kPositions);
    QCOMPARE(failures.size(), 0);
}

// For example because the memory is only enough for one of them
void TestSeveralEngines::goesOnWithFewer()
{
    AnalysisSetup *current = nullptr;
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(current->starts == 1 ? "" : "exits-at-start"); });
    current = &setup;
    setup.useEngines(3);
    setup.session.setGame(gameFromPgn(kGame));
    // The first one shall not be done before the others have given up.
    int lost = 0;
    connect(&setup.analyzers, &AnalyzerPool::failed, &setup.analysis, [&] { ++lost; });
    connect(&setup.analyzers, &AnalyzerPool::finished, &setup.analysis, [&] {
        QVERIFY(QTest::qWaitFor([&] { return lost > 0 || setup.analysis.evaluatedCount() == 0; }, 5000));
    }, Qt::QueuedConnection);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QVERIFY(lost > 0);
    QCOMPARE(setup.analysis.evaluatedCount(), kPositions);
    QVERIFY(setup.analysis.errorText().isEmpty());
}

void TestSeveralEngines::doesNotRepeatLostEngines()
{
    AnalysisSetup *current = nullptr;
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(current->starts == 1 ? "ignores-time" : "exits-at-start"); });
    current = &setup;
    setup.useEngines(3);
    setup.session.setGame(gameFromPgn(kGame));
    QSignalSpy failures(&setup.analyzers, &AnalyzerPool::failed);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return failures.size() == 2; }));
    const int starts = setup.starts;
    QTest::qWait(200);
    QCOMPARE(failures.size(), 2);
    QCOMPARE(setup.starts, starts);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Running); // The first one still searches.
}

void TestSeveralEngines::givesUpIfNoneWorks()
{
    AnalysisSetup setup("/does/not/exist");
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Failed));
    QCOMPARE(setup.starts, 1); // The others would only fail in the same way.
}

void TestSeveralEngines::pausesAndContinues()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    const auto pause = connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        if (setup.analysis.evaluatedCount() == 6)
            setup.analysis.pause();
    });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Paused));
    disconnect(pause);
    QVERIFY(childrenBecome(1));
    QCOMPARE(setup.analysis.evaluatedCount(), 6);
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.evaluatedCount(), kPositions);
}

void TestSeveralEngines::changesTheNumber()
{
    QString mode = "ignores-time";
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(mode); });
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return setup.starts == 4; }));
    setup.useEngines(2);
    QVERIFY(childrenBecome(2));
    mode.clear();
    setup.useEngines(8);
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.evaluatedCount() == kPositions - 2; }));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Running); // The first two still search.
}

void TestSeveralEngines::newGameEndsOldSearches()
{
    AnalysisSetup setup(TEST_ENGINE, [] { return QStringList("ignores-time"); });
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    setup.analysis.start();
    QSignalSpy updates(&setup.analyzers, &AnalyzerPool::updated);
    QVERIFY(QTest::qWaitFor([&] { return updates.size() >= 4; }));
    setup.session.setGame(gameFromPgn("1. d4 d5 1-0"));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
    updates.clear();
    QTest::qWait(100);
    QCOMPARE(updates.size(), 0);
    QCOMPARE(setup.analysis.evaluatedCount(), 0);
    QVERIFY(childrenBecome(1));
}

void TestSeveralEngines::boardGetsWhatIsLeft()
{
    // Never answers
    class Recording : public Engine
    {
    public:
        explicit Recording(QList<std::pair<SearchLimit, EngineOptions>> *searches) : searches_(searches) {}
        void start() override
        {
            setIdentity({"Recording", "1"}, {.threads = {1, 64}, .hashMb = {1, 4096}, .multiPv = {1, 5}});
            setStarting();
            setReady();
        }
        void beginSearch(SearchId, const Position &, const SearchLimit &limit) override { *searches_ << std::pair(limit, options()); }
        void endSearch() override {}

    private:
        QList<std::pair<SearchLimit, EngineOptions>> *searches_;
    };
    QList<std::pair<SearchLimit, EngineOptions>> searches;
    AnalysisSettings settings;
    settings.setProvider({.limits = {.threads = {1, 64}, .hashMb = {16, 2048}, .multiPv = {1, 5}}});
    settings.setThreads(4);
    settings.setMemory(256);
    GameSession session;
    AnalyzerPool analyzers([&] { return std::make_unique<Recording>(&searches); }, AnalysisCache({}, 1000));
    GameAnalysis analysis(&session, &settings, &analyzers);
    session.setGame(gameFromPgn(kGame));
    analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return searches.size() == 4; }));
    for (const auto &[limit, options] : searches) {
        QVERIFY(limit.nodes && !limit.time);
        QCOMPARE(options, (EngineOptions{.threads = 1, .hashMb = 16, .multiPv = 2}));
    }

    // A move that was tried out interrupts only one of them.
    session.exploreLine({"d2d4"});
    QVERIFY(QTest::qWaitFor([&] { return searches.size() == 5; }));
    QVERIFY(searches.constLast().first.time && !searches.constLast().first.nodes);
    QCOMPARE(searches.constLast().second, (EngineOptions{.threads = 1, .hashMb = 208, .multiPv = 2}));

    analysis.pause();
    analysis.setFollowsBoard(true);
    session.exploreLine({"d7d5"});
    QVERIFY(QTest::qWaitFor([&] { return searches.size() == 6; }));
    QCOMPARE(searches.constLast().second, (EngineOptions{.threads = 4, .hashMb = 256, .multiPv = 2}));
}

void TestSeveralEngines::triedMovesDoNotChangeTheGame()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.useEngines(4);
    setup.settings.setLineCount(5);
    setup.analysis.setFollowsBoard(true);
    setup.session.setGame(gameFromPgn(kGame));
    QSignalSpy results(&setup.analyzers, &AnalyzerPool::finished);
    connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        // Moves that were tried out, and positions of the game with more variations
        const int count = setup.analysis.evaluatedCount();
        setup.session.goTo(count / 2 * 2); // White is to move.
        if (count % 3 == 0)
            setup.session.exploreLine({"a2a4"});
    });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.evaluatedCount(), kPositions);
    QVERIFY(results.size() > kPositions);
    // The test engine reports two variations for the game and one for everything else.
    const auto forGame = std::ranges::count_if(results, [](const QVariantList &result) {
        return result.constFirst().value<Analysis>().variations.size() == 2;
    });
    QCOMPARE(forGame, kPositions);
}

void TestSeveralEngines::lockEndsAll()
{
    AnalysisSetup setup(TEST_ENGINE, [] { return QStringList("ignores-time"); });
    setup.useEngines(4);
    setup.session.setGame(gameFromPgn(kGame));
    setup.analysis.start();
    QSignalSpy updates(&setup.analyzers, &AnalyzerPool::updated);
    QVERIFY(QTest::qWaitFor([&] { return updates.size() >= 4; }));
    QCOMPARE(setup.starts, 4);
    QVERIFY(childrenBecome(4));

    updates.clear();
    QSignalSpy results(&setup.analyzers, &AnalyzerPool::finished);
    QSignalSpy failures(&setup.analyzers, &AnalyzerPool::failed);
    setup.analysis.setLocked(true);
    QVERIFY(childrenBecome(0));
    setup.analysis.start();
    for (int engine = 0; engine < 4; ++engine)
        setup.analyzers.analyze({}, gameSearch(AnalysisLevel::Fast), engine);
    QTest::qWait(100);
    QCOMPARE(updates.size() + results.size() + failures.size(), 0);
    QCOMPARE(setup.starts, 4);
    QCOMPARE(setup.analysis.evaluatedCount(), 0);

    setup.analysis.setLocked(false);
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return setup.starts == 8; }));
}

void TestSeveralEngines::neverWaitsForHangingEngines_data()
{
    QTest::addColumn<std::function<void(GameAnalysis &)>>("action");
    QTest::newRow("lock") << std::function([](GameAnalysis &analysis) { analysis.setLocked(true); });
    QTest::newRow("pause") << std::function([](GameAnalysis &analysis) { analysis.pause(); });
    QTest::newRow("level") << std::function([](GameAnalysis &analysis) { analysis.setLevel(GameAnalysis::Fast); });
}

void TestSeveralEngines::neverWaitsForHangingEngines()
{
    QFETCH(std::function<void(GameAnalysis &)>, action);
    AnalysisSetup setup(TEST_ENGINE, [] { return QStringList("hangs"); });
    setup.useEngines(8);
    setup.session.setGame(gameFromPgn(kGame));
    QSignalSpy updates(&setup.analyzers, &AnalyzerPool::updated);
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return updates.size() == 8; }));

    QElapsedTimer timer;
    timer.start();
    action(setup.analysis);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    // One alone would take a second. The user interface has to go on.
    QVERIFY2(timer.elapsed() < 500, qPrintable(QString::number(timer.elapsed())));
}

void TestSeveralEngines::quittingWaitsForAllTogether()
{
    QElapsedTimer timer;
    {
        AnalysisSetup setup(TEST_ENGINE, [] { return QStringList("hangs"); });
        setup.useEngines(8);
        setup.session.setGame(gameFromPgn(kGame));
        QSignalSpy updates(&setup.analyzers, &AnalyzerPool::updated);
        setup.analysis.start();
        QVERIFY(QTest::qWaitFor([&] { return updates.size() == 8; }));
        timer.start();
    }
    QVERIFY2(timer.elapsed() < 3000, qPrintable(QString::number(timer.elapsed())));
    QVERIFY(childProcesses() <= 0);
}

void TestSeveralEngines::quittingEndsAll()
{
    for (const char *mode : {"", "ignores-time", "hangs"}) {
        {
            AnalysisSetup setup(TEST_ENGINE, [mode] { return QStringList(mode); });
            setup.useEngines(4);
            setup.session.setGame(gameFromPgn(kGame));
            setup.analysis.start();
            QVERIFY(QTest::qWaitFor([&] { return setup.starts == 4; }));
        }
        QVERIFY(childProcesses() <= 0);
    }
}

void TestSeveralEngines::expectsTheTime()
{
    QSettings().setValue("analysis/nodesPerSecond", 100'000);
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kGame));
    const double perPosition = static_cast<double>(*gameSearch(AnalysisLevel::Thorough).limit.nodes) / 100'000;
    QCOMPARE(setup.analysis.expectedSeconds(GameAnalysis::Thorough), std::ceil(17 * perPosition));
    setup.useEngines(4);
    QCOMPARE(setup.analysis.expectedSeconds(GameAnalysis::Thorough), std::ceil(5 * perPosition));
    // The test engine claims half of that speed.
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.expectedSeconds(GameAnalysis::Thorough), std::ceil(5 * 2 * perPosition));
    QCOMPARE(AnalysisSetup(TEST_ENGINE).analysis.expectedSeconds(GameAnalysis::Thorough), std::ceil(1 * 2 * perPosition));
}

void TestSeveralEngines::announcesTheExpectedTime()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kGame));
    int shown = 0;
    const auto show = [&] { shown = setup.analysis.expectedSeconds(GameAnalysis::Thorough); };
    show();
    connect(&setup.analysis, &GameAnalysis::expectedSecondsChanged, &setup.analysis, show);
    const int alone = shown;
    setup.useEngines(4);
    QVERIFY(shown < alone);
    QCOMPARE(shown, setup.analysis.expectedSeconds(GameAnalysis::Thorough));
    const int before = shown;
    setup.analysis.start(); // measures the speed
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QVERIFY(shown > before);
    QCOMPARE(shown, setup.analysis.expectedSeconds(GameAnalysis::Thorough));
    setup.session.setGame(gameFromPgn("1. e4 1-0"));
    QCOMPARE(shown, setup.analysis.expectedSeconds(GameAnalysis::Thorough));
}

QTEST_GUILESS_MAIN(TestSeveralEngines)
#include "tst_several_engines.moc"
