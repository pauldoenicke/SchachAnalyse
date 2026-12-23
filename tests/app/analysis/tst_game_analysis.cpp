// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis_setup.h"

#include "analysis/engine_result.h"
#include "core/notation/fen.h"

#include <QMetaMethod>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>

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
    void lockPreventsEverything();
    void levelStartsAgain();
    void reusesResults();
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
    PositionAnalyzer analyzer([] {
        return std::make_unique<UciEngine>([](QObject *parent) { return new ProcessChannel(TEST_ENGINE, {}, parent); });
    }, AnalysisCache({}, 1'000'000));
    GameAnalysis tested(&session, &analyzer);
    analysis = &tested;
    moves = tested.moves();
    tested.start();
    QVERIFY(QTest::qWaitFor([&] { return tested.state() == GameAnalysis::Finished; }));

    session.setGame(gameFromPgn("1. e4 *"));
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
    AnalysisSetup setup(TEST_ENGINE);
    const SearchSettings settings = searchSettings(AnalysisLevel::Fast);
    const Position first;
    const Position second{.moves = {"e2e4"}};
    QList<int> depths; // The test engine reports the number of the search as its depth.
    connect(&setup.analyzer, &PositionAnalyzer::finished, &setup.analyzer, [&](const Analysis &analysis) {
        depths << analysis.depth;
    });
    setup.analyzer.analyze(first, settings);
    QVERIFY(QTest::qWaitFor([&] { return depths.size() == 1; }));
    setup.analyzer.analyze(second, settings);
    QVERIFY(QTest::qWaitFor([&] { return depths.size() == 2; }));
    QCOMPARE(depths, QList({1, 2}));

    // Both are known now, and the answer to the first one is on its way when the second request comes.
    setup.analyzer.analyze(first, settings);
    setup.analyzer.analyze(second, settings);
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
    QCOMPARE(setup.analysis.errorText(), "Stockfish fehlt in dieser Installation.");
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
    QSignalSpy updates(&setup.analyzer, &PositionAnalyzer::updated);
    QSignalSpy results(&setup.analyzer, &PositionAnalyzer::finished);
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
    setup.analyzer.analyze({}, searchSettings(AnalysisLevel::Fast));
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

void TestGameAnalysis::worksInQml()
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import SchachAnalyse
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
