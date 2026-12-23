// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis_setup.h"

#include "core/notation/fen.h"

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
    void restartsAfterCrash();
    void givesUpAfterCrashes();
    void reportsMissingEngine();
    void lockEndsEverything();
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
