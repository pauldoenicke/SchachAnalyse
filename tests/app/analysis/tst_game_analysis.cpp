// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis_setup.h"

#include "analysis/engine_result.h"
#include "core/notation/fen.h"

#include <QMetaMethod>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QThread>

#include <random>

namespace {

const QByteArray kFinished("1. e4 e5 2. Nf3 Nc6 1-0");
const QByteArray kOpen("1. e4 e5 2. Nf3 Nc6 *");
const QByteArray kMated("1. f3 e5 2. g4 Qh4# 0-1");

// Searches until it is stopped, so that nothing finishes by itself.
QStringList endless()
{
    return {"ignores-time"};
}

// Calls a function for every signal of an object, no matter which.
class SignalWatcher : public QObject
{
    Q_OBJECT

public:
    explicit SignalWatcher(std::function<void()> callback) : callback_(std::move(callback)) { }

    void watch(const QObject *object)
    {
        const QMetaMethod slot = metaObject()->method(metaObject()->indexOfSlot("notice()"));
        const QMetaObject *type = object->metaObject();
        for (int i = QObject::staticMetaObject.methodCount(); i < type->methodCount(); ++i) {
            if (type->method(i).methodType() == QMetaMethod::Signal)
                connect(object, type->method(i), this, slot);
        }
    }

private slots:
    void notice() { callback_(); }

private:
    std::function<void()> callback_;
};

} // namespace

class TestGameAnalysis : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init() { QSettings().clear(); }

    void analyzesFinishedGame();
    void openGamesGetNoClasses();
    void positionsGetNoClasses();
    void knowsEndOfGameWithoutEngine();
    void pausesAndContinues();
    void pauseEndsTheSearch();
    void boardGoesFirst();
    void followsVariations();
    void newGameDropsEverything();
    void survivesChangesInSignals();
    void countsForOldGameUntilChanged();
    void passesMovesForRepetitions();
    void restartsAfterCrash();
    void countsCrashesPerPosition();
    void ignoresAnswerToReplacedRequest();
    void givesUpAfterCrashes();
    void reportsMissingEngine();
    void lockEndsEverything();
    void lockHidesEverythingBeforeFirstSignal();
    void lockDuringRememberedResults();
    void lockPreventsEverything();
    void levelStartsAgain();
    void evaluatesTriedMovesAfterTheAnalysis();
    void moreLinesDoNotChangeClasses();
    void findsMovesOfAClass();
    void retriesThePosition();
    void showsDownloadAndChangesTheEngine();
    void settingsAreStoredWithinLimits();
    void settingsReachTheEngine();
    void newLevelWaitsForTheNextStart();
    void rememberedResultsArriveTogether();
    void reusesResults();
    void remembersOnlyCompleteBoardSearches();
    void worksInQml();
};

void TestGameAnalysis::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
}

void TestGameAnalysis::analyzesFinishedGame()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
    QCOMPARE(setup.starts, 0);
    QVERIFY(setup.analysis.isRated());

    // Results have to arrive one by one while the analysis is running.
    QList<int> evaluated;
    connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        evaluated << setup.analysis.moves()->evaluatedCount();
    });
    setup.analysis.start();
    QCOMPARE(setup.analysis.state(), GameAnalysis::Running);
    QVERIFY(setup.waitFor(GameAnalysis::Finished));

    QCOMPARE(evaluated, QList({1, 2, 3, 4, 5}));
    QCOMPARE(setup.analysis.progress(), 1.0);
    // The engine always claims that the side to move is slightly better, so every move loses the same.
    QVERIFY(setup.analysis.whiteAccuracy() > 70 && setup.analysis.whiteAccuracy() < 90);
    QCOMPARE(setup.analysis.blackAccuracy(), setup.analysis.whiteAccuracy());
    QCOMPARE(setup.analysis.moves()->count(0, MoveEvaluation::Theory), 2);
    QCOMPARE(setup.analysis.moves()->count(1, MoveEvaluation::Theory), 2);
    QCOMPARE(setup.move(0).moveClass, MoveEvaluation::Unrated);
    QCOMPARE(setup.move(1).moveClass, MoveEvaluation::Theory);
    QCOMPARE(setup.move(1).bestMove, "e4");
    QCOMPARE(setup.move(1).loss, 0.0);
    QCOMPARE(setup.move(1).scoreText, "-0,3");
    QCOMPARE(setup.analysis.position().lines.size(), 2);
    QCOMPARE(setup.analysis.position().lines.constFirst().text, "1. e4 e5");
}

void TestGameAnalysis::openGamesGetNoClasses()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kOpen));
    QVERIFY(!setup.analysis.isRated());
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    for (int row = 0; row < 5; ++row) {
        QVERIFY(setup.move(row).evaluated);
        QCOMPARE(setup.move(row).moveClass, MoveEvaluation::Unrated);
        QCOMPARE(setup.move(row).loss, -1.0);
        QCOMPARE(setup.move(row).accuracy, -1.0);
    }
    QCOMPARE(setup.analysis.whiteAccuracy(), -1.0);
    QCOMPARE(setup.analysis.blackAccuracy(), -1.0);
}

void TestGameAnalysis::positionsGetNoClasses()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(core::Game(*core::readFen("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1").position));
    setup.analysis.setFollowsBoard(true);
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().complete; }));
    QCOMPARE(setup.analysis.position().scoreText, "+0,3");
    QVERIFY(!setup.analysis.isRated());
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
}

void TestGameAnalysis::knowsEndOfGameWithoutEngine()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kMated));
    setup.session.goToEnd();
    setup.analysis.setFollowsBoard(true);
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().valid; }));
    QCOMPARE(setup.analysis.position().scoreText, "-M0");
    QCOMPARE(setup.analysis.position().whitePoints, 0.0);
    QVERIFY(setup.analysis.position().lines.isEmpty());
    QCOMPARE(setup.starts, 0);
}

void TestGameAnalysis::pausesAndContinues()
{
    QString mode;
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(mode); });
    setup.session.setGame(gameFromPgn(kFinished));
    connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        if (setup.analysis.moves()->evaluatedCount() == 2)
            setup.analysis.pause();
    });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Paused));
    QTest::qWait(50);
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 2);
    QCOMPARE(setup.analysis.progress(), 0.4);

    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 5);
    QCOMPARE(setup.starts, 1);
}

void TestGameAnalysis::pauseEndsTheSearch()
{
    QPointer<Engine> engine;
    AnalysisSettings settings;
    settings.setThreads(1);
    GameSession session;
    AnalyzerPool analyzers([&] {
        auto created = std::make_unique<UciEngine>([](QObject *parent) { return new ProcessChannel(TEST_ENGINE, endless(), parent); });
        engine = created.get();
        return created;
    }, AnalysisCache({}, 1000));
    GameAnalysis analysis(&session, &settings, &analyzers);
    session.setGame(gameFromPgn(kFinished));
    analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return engine && engine->state() == Engine::State::Searching; }));
    analysis.pause();
    QVERIFY(QTest::qWaitFor([&] { return engine->state() == Engine::State::Ready; }));
}

void TestGameAnalysis::boardGoesFirst()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.session.goTo(2);
    QList<int> order;
    connect(setup.analysis.moves(), &QAbstractItemModel::dataChanged, &setup.analysis, [&](const QModelIndex &first) { order << first.row(); });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(order, QList({2, 4, 3, 1, 0}));
}

void TestGameAnalysis::followsVariations()
{
    AnalysisSetup setup(TEST_ENGINE);
    core::Game game = gameFromPgn(kFinished);
    const auto variation = game.explore(core::Game::kStart, {core::Square::at(3, 1), core::Square::at(3, 3)}); // d4
    setup.session.setGame(game);
    setup.analysis.setFollowsBoard(true);
    setup.session.goTo(static_cast<int>(*variation));
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.openingCode() == "A40" && setup.analysis.position().complete; }));
    QVERIFY(!setup.analysis.moves()->ofNode(setup.session.currentNode()).evaluated);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);

    // The analysis of the game does not need the variation.
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 5);
}

void TestGameAnalysis::newGameDropsEverything()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    bool changed = false;
    connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        if (setup.analysis.moves()->evaluatedCount() == 3 && !changed) {
            changed = true;
            // Shorter, and its end is known without an engine
            setup.session.setGame(gameFromPgn("1. f3 *"));
        }
    }, Qt::QueuedConnection);
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return changed; }));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
    QCOMPARE(setup.analysis.moves()->rowCount(), 2);
    QTest::qWait(50);
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 0);
    QVERIFY(!setup.analysis.position().valid);

    // A longer one with a mate at the end, while the old one is still being searched
    setup.analysis.start();
    setup.session.setGame(gameFromPgn(kMated));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 5);
    QCOMPARE(setup.move(4).scoreText, "-M0");
}

// Whoever hears about the progress may react at once. The position on the board goes first, then the end of the
// game follows. It needs no engine, so its signal comes in the middle of the choice of the next position.
void TestGameAnalysis::survivesChangesInSignals()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kMated));
    const auto pause = connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        if (setup.analysis.moves()->evaluatedCount() == 2)
            setup.analysis.pause();
    });
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Paused));
    QTest::qWait(50);
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 2);
    disconnect(pause);

    setup.session.setGame(gameFromPgn(kMated));
    bool changed = false;
    const auto replace = connect(&setup.analysis, &GameAnalysis::progressChanged, &setup.analysis, [&] {
        if (setup.analysis.moves()->evaluatedCount() == 2 && !std::exchange(changed, true))
            setup.session.setGame(gameFromPgn("1. e4 *"));
    });
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return changed; }));
    QTest::qWait(50);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
    QCOMPARE(setup.analysis.moves()->rowCount(), 2);
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 0);
    disconnect(replace);

    // The end of the analysis is a signal, too.
    AnalysisSetup other(TEST_ENGINE);
    other.session.setGame(gameFromPgn(kMated));
    connect(&other.analysis, &GameAnalysis::stateChanged, &other.analysis, [&] {
        if (other.analysis.state() == GameAnalysis::Finished && other.session.game().header("Event").empty()) {
            other.session.setGame(gameFromPgn("[Event \"Next\"]\n\n1. e4 e5 1-0"));
            other.analysis.start();
        }
    });
    other.analysis.start();
    QVERIFY(QTest::qWaitFor([&] {
        return other.analysis.moves()->rowCount() == 3 && other.analysis.state() == GameAnalysis::Finished;
    }));
    QCOMPARE(other.analysis.moves()->evaluatedCount(), 3);
}

// Others hear about a new game before the analysis does.
void TestGameAnalysis::countsForOldGameUntilChanged()
{
    GameSession session;
    MoveEvaluationModel *moves = nullptr;
    GameAnalysis *analysis = nullptr;
    int theory = -1;
    connect(&session, &GameSession::gameChanged, &session, [&] {
        if (!moves)
            return;
        theory = moves->count(0, MoveEvaluation::Theory) + moves->count(1, MoveEvaluation::Theory);
        analysis->start();
    });
    session.setGame(gameFromPgn(kFinished));
    AnalyzerPool analyzers([] {
        return std::make_unique<UciEngine>([](QObject *parent) { return new ProcessChannel(TEST_ENGINE, {}, parent); });
    }, AnalysisCache({}, 1'000'000));
    AnalysisSettings settings;
    GameAnalysis tested(&session, &settings, &analyzers);
    analysis = &tested;
    moves = tested.moves();
    tested.start();
    QVERIFY(QTest::qWaitFor([&] { return tested.state() == GameAnalysis::Finished; }));

    session.setGame(gameFromPgn("1. d4 *"));
    QCOMPARE(theory, 4);
    // A start in the same signal already belongs to the new game.
    QCOMPARE(tested.state(), GameAnalysis::Running);
    QVERIFY(QTest::qWaitFor([&] { return tested.state() == GameAnalysis::Finished; }));
    QCOMPARE(moves->evaluatedCount(), 2);
}

void TestGameAnalysis::passesMovesForRepetitions()
{
    const core::Game game = gameFromPgn("1. e4 Nf6 2. Nc3 Ng8 3. Nb1 Nf6 *");
    const Position last = enginePosition(game, game.mainLine().back());
    QCOMPARE(last.fen, "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    QCOMPARE(last.moves, QStringList({"g8f6", "b1c3", "f6g8", "c3b1", "g8f6"}));
    QVERIFY(enginePosition(game, game.mainLine().at(1)).moves.isEmpty());
    QVERIFY(enginePosition(game, core::Game::kStart).moves.isEmpty());
}

void TestGameAnalysis::restartsAfterCrash()
{
    AnalysisSetup *current = nullptr;
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(current->starts <= 2 ? "crashes" : ""); });
    current = &setup;
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.starts, 3);
    QVERIFY(setup.analysis.errorText().isEmpty());
}

// The engine crashes four times, but never at the same position twice.
void TestGameAnalysis::countsCrashesPerPosition()
{
    AnalysisSetup setup(TEST_ENGINE, [] { return QStringList("crashes-later"); });
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.state() != GameAnalysis::Running; }, 20'000));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Finished);
    QCOMPARE(setup.starts, 5);
}

void TestGameAnalysis::ignoresAnswerToReplacedRequest()
{
    // On its own, because GameAnalysis only expects results that it has asked for.
    AnalyzerPool analyzers([] {
        return std::make_unique<UciEngine>([](QObject *parent) { return new ProcessChannel(TEST_ENGINE, {}, parent); });
    }, AnalysisCache({}, 1'000'000));
    const SearchSettings settings = gameSearch(AnalysisLevel::Fast);
    const Position first;
    const Position second{.moves = {"e2e4"}};
    QList<int> depths; // The test engine reports the number of the search as its depth.
    connect(&analyzers, &AnalyzerPool::finished, &analyzers, [&](const Analysis &analysis) {
        depths << analysis.depth;
    });
    analyzers.analyze(first, settings);
    QVERIFY(QTest::qWaitFor([&] { return depths.size() == 1; }));
    analyzers.analyze(second, settings);
    QVERIFY(QTest::qWaitFor([&] { return depths.size() == 2; }));
    QCOMPARE(depths, QList({1, 2}));

    // Both are known now, and the answer to the first one is on its way when the second request comes.
    analyzers.analyze(first, settings);
    analyzers.analyze(second, settings);
    QTest::qWait(20);
    QCOMPARE(depths, QList({1, 2, 2}));
}

void TestGameAnalysis::givesUpAfterCrashes()
{
    QString mode = "crashes";
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(mode); });
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    QVERIFY(setup.waitFor(GameAnalysis::Failed));
    QCOMPARE(setup.starts, 3);
    QVERIFY(!setup.analysis.errorText().isEmpty());

    // The user can try again.
    mode.clear();
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QVERIFY(setup.analysis.errorText().isEmpty());
}

void TestGameAnalysis::reportsMissingEngine()
{
    AnalysisSetup setup("/does/not/exist");
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    QVERIFY(setup.waitFor(GameAnalysis::Failed));
    QCOMPARE(setup.starts, 1);
    QCOMPARE(setup.analysis.errorText(), "Stockfish fehlt in dieser Installation. Installiere OwlMate neu.");
}

void TestGameAnalysis::lockEndsEverything()
{
    QString mode;
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(mode); });
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.setFollowsBoard(true);
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QVERIFY(setup.analysis.position().valid);
    QVERIFY(setup.analysis.moves()->ofNode(1).evaluated);

    setup.analysis.setLocked(true);
    QVERIFY(!setup.analysis.position().valid);
    QVERIFY(!setup.analysis.moves()->ofNode(1).evaluated);
    QCOMPARE(setup.analysis.whiteAccuracy(), -1.0);
    QCOMPARE(setup.analysis.progress(), 0.0);
    setup.session.goTo(1);
    QTest::qWait(20);
    QVERIFY(setup.analysis.openingName().isEmpty());
    QVERIFY(!setup.analysis.position().valid);

    // During a search
    mode = "ignores-time";
    setup.analysis.setLocked(false);
    setup.analysis.setLevel(GameAnalysis::Fast);
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().valid; }));
    QVERIFY(!setup.analysis.position().complete);
    QSignalSpy updates(&setup.analyzers, &AnalyzerPool::updated);
    QSignalSpy results(&setup.analyzers, &AnalyzerPool::finished);
    setup.analysis.setLocked(true);
    QVERIFY(!setup.analysis.position().valid);
    QTest::qWait(50);
    QCOMPARE(updates.size() + results.size(), 0);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
}

void TestGameAnalysis::lockHidesEverythingBeforeFirstSignal()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.session.goToEnd();
    setup.analysis.setFollowsBoard(true);
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));

    const GameAnalysis &analysis = setup.analysis;
    const auto visible = [&] {
        QStringList names;
        const auto check = [&](bool condition, const char *name) {
            if (condition)
                names << name;
        };
        MoveEvaluationModel *moves = setup.analysis.moves();
        check(analysis.position().valid || !analysis.position().lines.isEmpty(), "position");
        check(!analysis.openingName().isEmpty() || !analysis.openingCode().isEmpty(), "opening");
        check(analysis.whiteAccuracy() >= 0 || analysis.blackAccuracy() >= 0, "accuracy");
        check(analysis.progress() > 0, "progress");
        check(analysis.state() != GameAnalysis::Idle, "state");
        check(!analysis.isLocked(), "unlocked");
        for (int row = 0; row < moves->rowCount(); ++row) {
            const MoveEvaluation evaluation = setup.move(row);
            check(evaluation.evaluated || !evaluation.bestMove.isEmpty() || evaluation.loss >= 0
                      || evaluation.moveClass != MoveEvaluation::Unrated, "row");
            check(moves->ofNode(row).evaluated, "node");
        }
        check(moves->count(0, MoveEvaluation::Theory) > 0, "count");
        return names;
    };
    QCOMPARE(visible().size(), 6 + 5 + 5 + 1); // Everything is there, so the check can find something.

    int signalCount = 0;
    QStringList found;
    const auto look = [&] {
        ++signalCount;
        found += visible();
    };
    // Every signal of both objects, also those that are added later
    SignalWatcher watcher(look);
    for (const QObject *object : {static_cast<const QObject *>(&analysis), static_cast<const QObject *>(setup.analysis.moves())})
        watcher.watch(object);
    setup.analysis.setLocked(true);
    QVERIFY(signalCount >= 5);
    QCOMPARE(found, QStringList());
}

// Results from the cache arrive in one go, and their progress is announced later. Nothing of that may come through.
void TestGameAnalysis::lockDuringRememberedResults()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));

    setup.session.setGame(gameFromPgn(kFinished));
    bool locked = false;
    const auto lock = connect(setup.analysis.moves(), &QAbstractItemModel::dataChanged, &setup.analysis, [&] {
        if (setup.analysis.evaluatedCount() == 3 && !std::exchange(locked, true))
            setup.analysis.setLocked(true);
    });
    int signalCount = 0;
    int readable = 0;
    SignalWatcher watcher([&] {
        // The signal that leads to the lock itself still belongs to the time before.
        if (!setup.analysis.isLocked())
            return;
        ++signalCount;
        readable += setup.analysis.position().valid || !setup.analysis.openingName().isEmpty() || setup.analysis.progress() > 0
            || setup.analysis.state() != GameAnalysis::Idle || setup.analysis.whiteAccuracy() >= 0
            || setup.analysis.moves()->whitePoints() != QList<double>(5, -1)
            || setup.analysis.moves()->next(0, -1, {MoveEvaluation::Theory}) >= 0;
    });
    watcher.watch(&setup.analysis);
    watcher.watch(setup.analysis.moves());
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return locked; }));
    QTest::qWait(100);
    QVERIFY(signalCount >= 5);
    QCOMPARE(readable, 0);
    disconnect(lock);
}

void TestGameAnalysis::lockPreventsEverything()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.analysis.setLocked(true);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.setFollowsBoard(true);
    setup.analysis.start();
    setup.analysis.setLevel(GameAnalysis::Thorough);
    setup.analysis.start();
    setup.session.goToEnd();
    setup.analyzers.analyze({}, gameSearch(AnalysisLevel::Fast));
    QTest::qWait(50);
    QCOMPARE(setup.engines, 0);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
    QCOMPARE(setup.analysis.moves()->evaluatedCount(), 0);

    // Afterwards the board is evaluated again by itself.
    setup.analysis.setLocked(false);
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().complete; }));
}

void TestGameAnalysis::levelStartsAgain()
{
    QSettings().setValue("analysis/level", 99);
    AnalysisSetup setup(TEST_ENGINE, endless);
    QCOMPARE(setup.analysis.level(), GameAnalysis::Thorough);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().valid; }));
    setup.analysis.setLevel(GameAnalysis::Fast);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Running);
    QVERIFY(!setup.analysis.position().valid);
    QCOMPARE(AnalysisSetup(TEST_ENGINE).analysis.level(), GameAnalysis::Fast);
}

void TestGameAnalysis::evaluatesTriedMovesAfterTheAnalysis()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    setup.session.exploreLine({"d2d4", "d7d5", "a1a8", "e2e4"}); // Everything after the illegal move is left out.
    QCOMPARE(setup.session.lastMove(), "1. d4");
    QVERIFY(setup.session.isModified());
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().complete; }));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Finished);
    QCOMPARE(setup.analysis.moves()->ofNode(setup.session.currentNode()).moveClass, MoveEvaluation::Unrated);
    QCOMPARE(setup.analysis.moves()->rowOf(setup.session.currentNode()), 0);
    setup.session.goForward();
    QCOMPARE(setup.session.lastMove(), "1… d5");
    QVERIFY(setup.session.atEnd());
}

void TestGameAnalysis::moreLinesDoNotChangeClasses()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.settings.setLineCount(4);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.setFollowsBoard(true);
    QSignalSpy results(&setup.analyzers, &AnalyzerPool::finished);
    QVERIFY(QTest::qWaitFor([&] { return results.size() == 2; })); // two variations for the class, then four
    const auto variations = [&](int i) { return results.at(i).constFirst().value<Analysis>().variations.size(); };
    QCOMPARE(variations(0), 2);
    // The test engine only knows one or two variations.
    QCOMPARE(variations(1), 1);
    QCOMPARE(setup.analysis.position().lines.size(), 1);
    QVERIFY(setup.move(0).evaluated);
    // Fewer need no search.
    setup.settings.setLineCount(1);
    QCOMPARE(setup.analysis.position().lines.size(), 1);
    QTest::qWait(20);
    QCOMPARE(results.size(), 2);
}

void TestGameAnalysis::findsMovesOfAClass()
{
    AnalysisSetup setup(TEST_ENGINE, [] { return QStringList("mates"); });
    setup.session.setGame(gameFromPgn("1. e4 e5 2. a3 h5 3. a4 h4 1-0"));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    const MoveEvaluationModel *moves = setup.analysis.moves();
    QCOMPARE(moves->count(0, MoveEvaluation::Miss), 2);
    QCOMPARE(moves->count(1, MoveEvaluation::Miss), 3);
    QCOMPARE(moves->next(0, -1, {MoveEvaluation::Miss}), moves->at(2).node);
    QCOMPARE(moves->next(moves->at(3).node, 1, {MoveEvaluation::Miss}), moves->at(4).node);
    QCOMPARE(moves->next(moves->at(5).node, 0, {MoveEvaluation::Miss}), moves->at(3).node); // starts again
    QCOMPARE(moves->next(0, 0, {MoveEvaluation::Great}), -1);
    QCOMPARE(moves->next(0, -1, {MoveEvaluation::Great, MoveEvaluation::Miss}), moves->at(2).node);
    QCOMPARE(moves->next(0, -1, {}), -1);
    QCOMPARE(moves->at(0).scoreText, "M3");
    QCOMPARE(moves->at(1).scoreText, "-M3");
    QCOMPARE(setup.analysis.position().scoreName, "Matt in 3 für Weiß");
}

void TestGameAnalysis::retriesThePosition()
{
    QString mode = "crashes";
    AnalysisSetup setup(TEST_ENGINE, [&] { return QStringList(mode); });
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    setup.analysis.setFollowsBoard(true);
    QVERIFY(QTest::qWaitFor([&] { return !setup.analysis.errorText().isEmpty(); }));
    QCOMPARE(setup.analysis.state(), GameAnalysis::Idle);
    mode.clear();
    setup.analysis.retry();
    QVERIFY(setup.analysis.errorText().isEmpty());
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.position().complete; }));
}

void TestGameAnalysis::showsDownloadAndChangesTheEngine()
{
    // Never becomes ready
    class Downloading : public Engine
    {
    public:
        void start() override { setStarting(); }
        void beginSearch(SearchId, const Position &, const SearchLimit &) override {}
        void endSearch() override {}
    };
    QStringList created;
    QPointer<Engine> engine;
    AnalysisSettings settings;
    settings.setProvider({.variants = {{"lite", 7'300'000}, {"full", 110'000'000}}, .create = [&](const QString &id) {
        created << id;
        auto downloading = std::make_unique<Downloading>();
        engine = downloading.get();
        return downloading;
    }});
    QCOMPARE(settings.engines().constFirst().text, "Kompakt (Download 7,3 MB)");
    QCOMPARE(settings.engine(), "lite");
    GameSession session;
    AnalyzerPool analyzers([&] { return settings.createEngine(); }, AnalysisCache({}, 1000));
    GameAnalysis analysis(&session, &settings, &analyzers);
    session.setGame(gameFromPgn(kFinished));
    analysis.start();
    QCOMPARE(analysis.download(), -1.0);
    emit engine->loading(50, 200);
    QCOMPARE(analysis.download(), 0.25);

    settings.setEngine("full");
    QCOMPARE(created, QStringList({"lite", "full"}));
    QCOMPARE(analysis.state(), GameAnalysis::Running);
    QCOMPARE(analysis.download(), -1.0);
    emit engine->loading(1, 0); // unknown size
    QCOMPARE(analysis.download(), 0.0);

    settings.reset();
    QCOMPARE(settings.engine(), "lite");
}

void TestGameAnalysis::settingsAreStoredWithinLimits()
{
    {
        AnalysisSettings settings;
        QVERIFY(settings.threads() >= 1 && settings.threads() <= QThread::idealThreadCount());
        settings.setLineCount(3);
        settings.setMemory(64);
        settings.setShowsBar(false);
        settings.setThreads(1);
        AnalysisSetup(TEST_ENGINE).analysis.setFollowsBoard(true);
    }
    const AnalysisSettings stored;
    QCOMPARE(stored.lineCount(), 3);
    QCOMPARE(stored.memory(), 64);
    QCOMPARE(stored.threads(), 1);
    QVERIFY(!stored.showsBar());
    QVERIFY(AnalysisSetup("/does/not/exist").analysis.followsBoard());

    QSettings().setValue("analysis/threads", 100'000);
    QSettings().setValue("analysis/memory", -5);
    QSettings().setValue("analysis/lines", "rubbish");
    QSettings().setValue("analysis/engine", "unknown");
    const AnalysisSettings damaged;
    QCOMPARE(damaged.threads(), damaged.threadChoices().constLast());
    QCOMPARE(damaged.memory(), 16);
    QCOMPARE(damaged.lineCount(), 1);
    QCOMPARE(damaged.engine(), "bundled");

    // From a version with other choices. One of the present ones always applies.
    QSettings().setValue("analysis/memory", 100);
    QCOMPARE(AnalysisSettings().memory(), 64);
}

void TestGameAnalysis::settingsReachTheEngine()
{
    // Answers every search at once
    class Recording : public Engine
    {
    public:
        explicit Recording(QList<EngineOptions> *searches) : searches_(searches) {}
        void start() override
        {
            setIdentity({"Recording", "1"}, {.threads = {1, 64}, .hashMb = {1, 4096}, .multiPv = {1, 5}});
            setStarting();
            setReady();
        }
        void beginSearch(SearchId, const Position &, const SearchLimit &) override { *searches_ << options(); }
        void endSearch() override {}

    private:
        QList<EngineOptions> *searches_;
    };
    if (QThread::idealThreadCount() < 2)
        QSKIP("Needs a choice of threads");
    QList<EngineOptions> searches;
    AnalysisSettings settings;
    settings.setThreads(2);
    settings.setMemory(256);
    GameSession session;
    AnalyzerPool analyzers([&] { return std::make_unique<Recording>(&searches); }, AnalysisCache({}, 1000));
    GameAnalysis analysis(&session, &settings, &analyzers);
    analysis.setFollowsBoard(true);
    QVERIFY(QTest::qWaitFor([&] { return !searches.isEmpty(); }));
    QCOMPARE(searches.constFirst(), (EngineOptions{.threads = 2, .hashMb = 256, .multiPv = 2}));
}

void TestGameAnalysis::newLevelWaitsForTheNextStart()
{
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    setup.analysis.setLevel(GameAnalysis::Fast);
    QVERIFY(setup.analysis.isOutdated());
    QCOMPARE(setup.analysis.state(), GameAnalysis::Finished);
    QCOMPARE(setup.analysis.evaluatedCount(), 5);
    QVERIFY(setup.analysis.whiteAccuracy() > 0);
    setup.analysis.setLevel(GameAnalysis::Normal);
    QVERIFY(!setup.analysis.isOutdated());

    setup.analysis.setLevel(GameAnalysis::Fast);
    setup.analysis.start();
    QVERIFY(!setup.analysis.isOutdated());
    QCOMPARE(setup.analysis.state(), GameAnalysis::Running);
    QCOMPARE(setup.analysis.evaluatedCount(), 0);
    connect(setup.analysis.moves(), &QAbstractItemModel::dataChanged, &setup.analysis, [&] {
        if (setup.analysis.evaluatedCount() == 2)
            setup.analysis.pause();
    });
    QVERIFY(setup.waitFor(GameAnalysis::Paused));
    setup.analysis.setLevel(GameAnalysis::Thorough);
    QCOMPARE(setup.analysis.state(), GameAnalysis::Paused);
    QCOMPARE(setup.analysis.evaluatedCount(), 2);
    setup.analysis.start(); // from the beginning, because levels must not be mixed
    QCOMPARE(setup.analysis.evaluatedCount(), 0);
}

void TestGameAnalysis::rememberedResultsArriveTogether()
{
    // Random moves with a fixed seed that leads to a long game
    std::mt19937 random(5);
    core::Game game;
    for (int move = 0; move < 250; ++move) {
        const std::vector<core::Move> moves = game.node(game.mainLine().back()).position.legalMoves();
        if (moves.empty() || !game.play(moves[random() % moves.size()]))
            break;
    }
    game.setResult(core::Result::Draw);
    AnalysisSetup setup(TEST_ENGINE);
    setup.session.setGame(game);
    setup.analysis.start();
    QVERIFY2(setup.waitFor(GameAnalysis::Finished, 60'000), // many positions for a slow computer
             qPrintable(QStringLiteral("%1 of %2").arg(setup.analysis.evaluatedCount()).arg(setup.analysis.positionCount())));
    QVERIFY(setup.analysis.positionCount() > 150);

    setup.session.setGame(game);
    QSignalSpy results(&setup.analyzers, &AnalyzerPool::finished);
    QSignalSpy progress(&setup.analysis, &GameAnalysis::progressChanged);
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QCOMPARE(setup.analysis.evaluatedCount(), setup.analysis.positionCount());
    // Not one turn of the event loop and one signal for each position
    QVERIFY2(results.size() < 50, qPrintable(QString::number(results.size())));
    QVERIFY2(progress.size() < 50, qPrintable(QString::number(progress.size())));
}

void TestGameAnalysis::reusesResults()
{
    const QTemporaryDir folder;
    const QString file = folder.filePath("cache/analysis.cache");
    {
        AnalysisSetup setup(TEST_ENGINE, [] { return QStringList(); }, file);
        setup.session.setGame(gameFromPgn(kFinished));
        setup.analysis.start();
        QVERIFY(setup.waitFor(GameAnalysis::Finished));
    }
    // This engine never finishes a search, so everything has to come from the file.
    AnalysisSetup setup(TEST_ENGINE, endless, file);
    setup.session.setGame(gameFromPgn(kFinished));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished));
    QVERIFY(setup.analysis.whiteAccuracy() > 0);

    setup.analysis.setLevel(GameAnalysis::Thorough);
    setup.analysis.start();
    QVERIFY(!setup.waitFor(GameAnalysis::Finished, 100));
}

// With few threads left over, the time may be up long before the depth is reached. That is not worth keeping.
void TestGameAnalysis::remembersOnlyCompleteBoardSearches()
{
    AnalysisCache cache({}, 100'000);
    const SearchSettings settings{.limit = {.depth = 2, .time = std::chrono::seconds(1)}, .options = {}};
    // The depth of the test engine is the number of the search.
    PositionAnalyzer analyzer([] {
        return std::make_unique<UciEngine>([](QObject *parent) { return new ProcessChannel(TEST_ENGINE, {}, parent); });
    }, &cache);
    QSignalSpy results(&analyzer, &PositionAnalyzer::finished);
    for (const int depth : {1, 2}) {
        QVERIFY(!analyzer.remembered({}, settings));
        analyzer.analyze({}, settings);
        QVERIFY(results.wait());
        QCOMPARE(results.constLast().constFirst().value<Analysis>().depth, depth);
    }
    QVERIFY(analyzer.remembered({}, settings));
}

void TestGameAnalysis::worksInQml()
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import OwlMate
        QtObject {
            property int state: GameAnalysis.state
            property bool idle: GameAnalysis.state === GameAnalysis.Idle
            property int rows: GameAnalysis.moves.rowCount()
            property int moveClass: GameAnalysis.moves.ofNode(0).moveClass
            property int unrated: MoveEvaluation.Unrated
            property int blunder: MoveEvaluation.Blunder
            property int brilliant: GameAnalysis.moves.count(0, MoveEvaluation.Brilliant)
            property string score: GameAnalysis.position.scoreText
        })", {});
    const std::unique_ptr<QObject> object(component.create());
    QVERIFY2(object, qPrintable(component.errorString()));
    QVERIFY(object->property("idle").toBool());
    QCOMPARE(object->property("rows").toInt(), 1);
    QCOMPARE(object->property("moveClass").toInt(), -1);
    QCOMPARE(object->property("unrated").toInt(), -1);
    QCOMPARE(object->property("blunder").toInt(), 9);
    QCOMPARE(object->property("brilliant").toInt(), 0);
}

QTEST_GUILESS_MAIN(TestGameAnalysis)
#include "tst_game_analysis.moc"
