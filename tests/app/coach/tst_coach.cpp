// SPDX-License-Identifier: GPL-3.0-or-later
// The coach as QML sees it, and above all when it has to be silent.
#include "../../core/coach/analyzed_game.h"

#include "coach/coach.h"
#include "core/notation/fen.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

namespace {

// Without an engine: the evaluations come from a file.
struct Setup
{
    explicit Setup(core::Game game, std::vector<std::optional<core::Evaluation>> evaluated = {})
        : evaluations(std::move(evaluated))
    {
        session.setGame(std::move(game));
        QCoreApplication::processEvents();
    }

    void goToPly(int ply)
    {
        session.goTo(static_cast<int>(session.game().mainLine()[ply]));
        QCoreApplication::processEvents();
    }

    std::vector<std::optional<core::Evaluation>> evaluations;
    GameSession session;
    PositionAnalyzer analyzer{[]() -> std::unique_ptr<Engine> { return nullptr; }, AnalysisCache({}, 0)};
    GameAnalysis analysis{&session, &analyzer};
    Coach coach{&session, &analysis, [this] { return core::Evaluations(evaluations); }};
};

Setup *operaSetup()
{
    AnalyzedGame opera = readAnalyzedGame("opera");
    return new Setup(opera.game, opera.evaluations);
}

void playMove(GameSession &session, const char *from, const char *to)
{
    const auto square = [](const char *name) { return (name[1] - '1') * 8 + name[0] - 'a'; };
    session.board()->select(square(from));
    session.moveSelectedTo(square(to));
    QCoreApplication::processEvents();
}

} // namespace

class TestCoach : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }
    void commentOnMoves();
    void summary();
    void silentWhileLocked();
    void silentForOpenGames();
    void silentForPositions();
    void silentForTriedOutMoves();
    void silentWithoutEvaluation();
    void silentAfterAnotherGame();
    void inQml();
};

void TestCoach::commentOnMoves()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    QCOMPARE(setup->coach.state(), Coach::NoMove);
    QVERIFY(!setup->coach.comment().valid);

    setup->goToPly(20); // 10... cxb5
    QCOMPARE(setup->coach.state(), Coach::Ready);
    const CoachComment weak = setup->coach.comment();
    QVERIFY(weak.valid);
    QVERIFY(weak.text.startsWith("Der Bauer schlägt auf b5 zurück."));
    QCOMPARE(weak.moveClass, MoveEvaluation::Inaccuracy);
    QCOMPARE(weak.squares, (QList<int>{33, 60})); // b5, e8
    QCOMPARE(weak.arrows, (QList<CoachArrow>{{52, 25, CoachArrow::Better}})); // e7 to b4
    QCOMPARE(weak.betterMove, "Db4+");
    QVERIFY(weak.betterLine.startsWith("10… Db4+ 11. "));
    QCOMPARE(weak.betterFrom, 52);
    QCOMPARE(weak.betterTo, 25);
    QCOMPARE(weak.betterNode, static_cast<int>(setup->session.game().mainLine()[19]));

    setup->goToPly(18); // 9... b5
    QCOMPARE(setup->coach.comment().arrows,
             (QList<CoachArrow>{{33, 26, CoachArrow::Effect}, {18, 33, CoachArrow::Reply}, {60, 59, CoachArrow::Better}}));

    setup->goToPly(19); // 10. Nxb5
    const CoachComment strong = setup->coach.comment();
    QCOMPARE(strong.moveClass, MoveEvaluation::Brilliant);
    QCOMPARE(strong.squares, QList<int>{33});
    QVERIFY(strong.betterMove.isEmpty() && strong.betterLine.isEmpty());
    QCOMPARE(strong.betterNode, -1);
}

void TestCoach::summary()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    QVERIFY(setup->coach.summary().startsWith("Der entscheidende Moment war 9… b5 von Schwarz: "));
    setup->evaluations[5].reset();
    emit setup->analysis.progressChanged();
    QVERIFY(setup->coach.summary().isEmpty());
}

void TestCoach::silentWhileLocked()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    setup->goToPly(10);
    QVERIFY(setup->coach.comment().valid);

    // Whoever is told about the lock must not find anything any more.
    bool leaked = false;
    connect(&setup->analysis, &GameAnalysis::positionChanged, this,
            [&] { leaked |= setup->coach.comment().valid || !setup->coach.summary().isEmpty(); });
    connect(&setup->coach, &Coach::changed, this,
            [&] { leaked |= setup->coach.comment().valid || !setup->coach.summary().isEmpty(); });
    setup->analysis.setLocked(true);
    QCOMPARE(setup->coach.state(), Coach::Locked);
    setup->goToPly(12);
    emit setup->analysis.progressChanged();
    QVERIFY(!setup->coach.comment().valid);
    QVERIFY(setup->coach.comment().text.isEmpty());
    QVERIFY(setup->coach.summary().isEmpty());
    QVERIFY(!leaked);
}

void TestCoach::silentForOpenGames()
{
    AnalyzedGame opera = readAnalyzedGame("opera");
    core::Game open;
    for (std::size_t ply = 1; ply < 20; ++ply)
        open.play(*opera.game.node(opera.game.mainLine()[ply]).move);
    opera.evaluations.resize(20);
    Setup setup(open, opera.evaluations);
    setup.goToPly(10);
    QCOMPARE(setup.coach.state(), Coach::NotFinished);
    QVERIFY(!setup.coach.comment().valid);
    QVERIFY(setup.coach.summary().isEmpty());
}

void TestCoach::silentForPositions()
{
    // Even checkmate on the board is no finished game without played moves.
    for (const char *fen : {"r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
                            "3R2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 0 1"}) {
        Setup setup(core::Game(*core::readFen(fen).position), {core::Evaluation{}});
        QCOMPARE(setup.coach.state(), Coach::NotFinished);
        QVERIFY(!setup.coach.comment().valid);
        QVERIFY(setup.coach.summary().isEmpty());
    }
}

void TestCoach::silentForTriedOutMoves()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    setup->goToPly(2);
    QVERIFY(setup->coach.comment().valid);
    playMove(setup->session, "a2", "a4");
    QVERIFY(!setup->session.game().node(setup->session.currentNode()).played);
    QCOMPARE(setup->coach.state(), Coach::TriedOut);
    QVERIFY(!setup->coach.comment().valid);
    setup->goToPly(3);
    QVERIFY(setup->coach.comment().valid);
}

void TestCoach::silentWithoutEvaluation()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    const std::optional<core::Evaluation> known = setup->evaluations[10];
    setup->evaluations[10].reset();
    setup->goToPly(10);
    QCOMPARE(setup->coach.state(), Coach::NotEvaluated);
    QVERIFY(!setup->coach.comment().valid);

    QSignalSpy changed(&setup->coach, &Coach::changed);
    setup->evaluations[10] = known;
    emit setup->analysis.progressChanged();
    QVERIFY(changed.count() > 0);
    QCOMPARE(setup->coach.state(), Coach::Ready);
}

void TestCoach::silentAfterAnotherGame()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    setup->goToPly(10);
    QVERIFY(setup->coach.comment().valid);
    // Until the event loop runs, the comment still belongs to the move before.
    setup->session.goForward();
    QVERIFY(!setup->coach.comment().valid);

    bool leaked = false;
    connect(&setup->session, &GameSession::positionChanged, this,
            [&] { leaked |= setup->coach.comment().valid || !setup->coach.summary().isEmpty(); });
    setup->session.setGame(core::Game()); // a new, open game
    QCOMPARE(setup->coach.state(), Coach::NotFinished);
    QVERIFY(!setup->coach.comment().valid);
    QVERIFY(setup->coach.summary().isEmpty());
    QVERIFY(!leaked);
}

void TestCoach::inQml()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import SchachAnalyse
        QtObject {
            required property Coach coach
            readonly property coachComment comment: coach.comment
            readonly property string text: coach.state === Coach.Ready ? comment.text : ""
            readonly property bool blunder: comment.moveClass === MoveEvaluation.Inaccuracy
            readonly property int replies: comment.arrows.filter(arrow => arrow.kind === CoachArrow.Better).length
        })", QUrl());
    const std::unique_ptr<QObject> object(component.createWithInitialProperties({{"coach", QVariant::fromValue(&setup->coach)}}));
    QVERIFY2(object, qPrintable(component.errorString()));
    QCOMPARE(object->property("text").toString(), QString());
    setup->goToPly(20);
    QCOMPARE(object->property("text").toString(), setup->coach.comment().text);
    QVERIFY(object->property("blunder").toBool());
    QCOMPARE(object->property("replies").toInt(), 1);
}

QTEST_GUILESS_MAIN(TestCoach)
#include "tst_coach.moc"
