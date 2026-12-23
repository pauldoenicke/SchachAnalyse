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
#include <QTranslator>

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
    AnalysisSettings settings;
    GameAnalysis analysis{&session, &settings, &analyzer};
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
    void arrows();
    void movesInTheText_data();
    void movesInTheText();
    void anotherLanguage();
    void summary();
    void silentWhileLocked();
    void silentForOpenGames();
    void silentForPositions();
    void silentForTriedOutMoves();
    void silentWithoutEvaluation();
    void silentAfterAnotherGame();
    void inQml();

private:
    int links_ = 0;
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
    QCOMPARE(weak.squares, QList<int>{33}); // b5
    QCOMPARE(weak.arrows, (QList<CoachArrow>{{26, 33, CoachArrow::Reply}, {52, 25, CoachArrow::Better}})); // c4 to b5, e7 to b4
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

// From the attacker to its targets, never the other way round
void TestCoach::arrows()
{
    const std::unique_ptr<Setup> opera(operaSetup());
    opera->goToPly(6); // 3... Bg4 pins the knight on f3 to the queen on d1.
    QCOMPARE(opera->coach.comment().arrows, (QList<CoachArrow>{{30, 21, CoachArrow::Effect}, {30, 3, CoachArrow::Effect}}));
    QCOMPARE(opera->coach.comment().squares, (QList<int>{30, 21, 3}));

    const AnalyzedGame capablanca = readAnalyzedGame("capablanca_tartakower");
    Setup setup(capablanca.game, capablanca.evaluations);
    setup.goToPly(79); // 40. Rg7+ attacks the king on g8 and the pawn on c7.
    QCOMPARE(setup.coach.comment().arrows, (QList<CoachArrow>{{54, 50, CoachArrow::Effect}, {54, 62, CoachArrow::Effect}}));
}

void TestCoach::movesInTheText_data()
{
    QTest::addColumn<QString>("name");
    for (const char *name : {"opera", "immortal", "byrne_fischer", "capablanca_tartakower"})
        QTest::newRow(name) << QString(name);
}

// The words are the same text, and every move in them can be played as it is written.
void TestCoach::movesInTheText()
{
    QFETCH(QString, name);
    const AnalyzedGame analyzed = readAnalyzedGame(name);
    Setup setup(analyzed.game, analyzed.evaluations);
    GameSession player; // so that the coach does not follow every move
    player.setGame(analyzed.game);
    const auto check = [&](const QList<CoachWord> &words, const QString &text) {
        QStringList joined;
        int moves = 0;
        for (const CoachWord &word : words) {
            joined << word.before + word.move + word.after;
            if (word.move.isEmpty())
                continue;
            ++moves;
            QVERIFY(word.path.leadsThrough(player.game()));
            player.follow(word.path);
            QVERIFY2(player.lastMove().endsWith(u' ' + word.move), qPrintable(text));
        }
        QCOMPARE(joined.join(u' '), text);
        links_ += moves;
    };
    links_ = 0;
    for (int ply = 1; ply < static_cast<int>(analyzed.evaluations.size()); ++ply) {
        setup.goToPly(ply);
        const CoachComment comment = setup.coach.comment();
        check(comment.words, comment.text);
        if (comment.betterNode >= 0) {
            player.follow(comment.betterPath);
            QVERIFY(player.lastMove().endsWith(u' ' + comment.betterMove));
        }
    }
    QVERIFY2(links_ > static_cast<int>(analyzed.evaluations.size()) / 3, qPrintable(QString::number(links_)));
    check(setup.coach.summaryWords(), setup.coach.summary());
}

// Marks every text that it is asked for.
class MarkingTranslator : public QTranslator
{
public:
    QString translate(const char *context, const char *source, const char *, int) const override
    {
        return qstrncmp(context, "Coach", 5) == 0 ? QStringLiteral("*") + QString::fromUtf8(source) : QString();
    }
    bool isEmpty() const override { return false; }
};

void TestCoach::anotherLanguage()
{
    const std::unique_ptr<Setup> setup(operaSetup());
    setup->goToPly(20);
    const QString german = setup->coach.comment().text;
    const QString summary = setup->coach.summary();
    QVERIFY(!german.contains(u'*') && !summary.contains(u'*'));

    QSignalSpy changed(&setup->coach, &Coach::changed);
    MarkingTranslator translator;
    QCoreApplication::installTranslator(&translator);
    QVERIFY(changed.count() > 0);
    QVERIFY(setup->coach.comment().text.startsWith(u'*'));
    QVERIFY(setup->coach.summary().startsWith(u'*'));
    QCoreApplication::removeTranslator(&translator);
    QCOMPARE(setup->coach.comment().text, german);
    QCOMPARE(setup->coach.summary(), summary);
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
