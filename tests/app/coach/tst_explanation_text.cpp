// SPDX-License-Identifier: GPL-3.0-or-later
#include "../../core/coach/analyzed_game.h"
#include "../../core/position_from_fen.h"

#include "coach/explanation_text.h"
#include "coach/summary_text.h"

#include <QRegularExpression>
#include <QTest>

using namespace core;

class TestExplanationText : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QTest::failOnWarning(); } // for example about wrong placeholders
    void everyMove_data();
    void everyMove();
    void knownMoves_data();
    void knownMoves();
    void missesAndGains_data();
    void missesAndGains();
    void atMostThreeSentencesForTheory();
    void summaries();
};

void TestExplanationText::everyMove_data()
{
    QTest::addColumn<QString>("name");
    for (const char *name : {"opera", "immortal", "byrne_fischer", "capablanca_tartakower"})
        QTest::newRow(name) << QString(name);
}

// Rule T2: at most three sentences
void TestExplanationText::everyMove()
{
    QFETCH(QString, name);
    const AnalyzedGame analyzed = readAnalyzedGame(name);
    static const QRegularExpression sentenceEnd(QStringLiteral(R"(\.(?= |$))"));
    static const QRegularExpression sentences(QStringLiteral(R"(^(\S[^.%]*\.)( \S[^.%]*\.)*$)"));
    for (std::size_t ply = 1; ply < analyzed.game.mainLine().size(); ++ply) {
        const std::optional<MoveExplanation> explanation = explainMove(analyzed.game, ply, analyzed.evaluations);
        const QString text = explanationText(*explanation);
        QVERIFY2(text.count(sentenceEnd) <= 3, qPrintable(text));
        QVERIFY2(sentences.match(text).hasMatch(), qPrintable(text));
        QVERIFY2(!text.contains(QStringLiteral("  ")), qPrintable(text));
        QCOMPARE(explanationText(*explainMove(analyzed.game, ply, analyzed.evaluations)), text);
    }
}

void TestExplanationText::knownMoves_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("ply");
    QTest::addColumn<QString>("text");
    const auto row = [](const char *title, const char *name, int move, bool white, const char *text) {
        QTest::newRow(title) << QString(name) << 2 * move - (white ? 1 : 0) << QString(text);
    };
    row("theory", "opera", 3, false,
        "Der Zug folgt weiter der Eröffnungstheorie. Der Läufer auf g4 fesselt den Springer auf f3, denn dahinter steht die "
        "Dame auf d1. Zugleich ist er damit entwickelt.");
    row("mistake", "opera", 6, false,
        "Es drohte Matt durch Dxf7#, das ist jetzt verhindert. Die beste Antwort ist Db3: Weiß bedroht jetzt den Bauern auf f7 "
        "und den Bauern auf b7 zugleich. Besser war Df6: Die Dame auf f6 deckt den Bauern auf f7 gegen den Angriff.");
    row("sacrifice", "opera", 10, true,
        "Weiß opfert den Springer auf b5 und steht auch dann auf Gewinn, wenn Schwarz annimmt.");
    row("loss that follows later", "opera", 10, false,
        "Der Bauer schlägt auf b5 zurück. Nach Lxb5+ folgt kurz darauf Lxd7+, und unterm Strich gewinnt Weiß eine Dame und "
        "einen Bauern für einen Turm und einen Läufer. Besser war Db4+: Damit ist der Springer auf f6 "
        "nicht mehr gefesselt.");
    row("gain without earlier captures", "opera", 12, true,
        "Jeder andere Zug wäre deutlich schwächer gewesen. Mit der langen Rochade bringt Weiß den König aus der Mitte und den Turm "
        "ins Spiel. Kurz darauf folgt Lxd7+, und unterm Strich gewinnt Weiß eine Dame für einen Turm.");
    row("gain that follows", "opera", 13, true,
        "Der Turm schlägt den Springer auf d7. Kurz darauf folgt Lxe7, und unterm Strich gewinnt Weiß eine Dame und einen "
        "Springer für einen Turm.");
    row("allowed mate", "opera", 15, false,
        "Der Springer schlägt den Läufer auf d7 und beendet damit das Schach. Danach erzwingt Weiß mit Db8+ das Matt in "
        "spätestens zwei Zügen. Besser war Dxd7, das hätte das schnelle Matt verhindert.");
    row("offered pawn", "immortal", 4, false,
        "Das ist Eröffnungstheorie: King's Gambit Accepted: Bishop's Gambit, Bryan Countergambit. Der Bauer auf b5 nimmt den "
        "Läufer auf c4 ins Visier. Schwarz bietet den Bauern auf b5 als Opfer an.");
    row("blunder", "immortal", 18, true,
        "Der Läufer auf d6 greift den Läufer auf c5 an. Der Turm auf a1 ist nicht gedeckt, Schwarz gewinnt mit Dxa1+ einen "
        "Turm. Besser war Te1: Weiß opfert den Turm auf g1 und steht auch dann auf Gewinn, wenn Schwarz annimmt.");
    row("checks that follow", "byrne_fischer", 18, true,
        "Der Läufer schlägt die Dame auf b6. Danach gerät der König von Weiß unter Beschuss: Schwarz gibt mehrmals Schach, zuerst "
        "mit Lxc4+. Besser war Dxc3: Die Dame schlägt den Springer auf c3.");
    row("passed pawn that follows", "capablanca_tartakower", 33, false,
        "Der angegriffene Springer weicht nach f5 aus. Nach gxf5 hat Weiß einen Freibauern auf g5, den kein gegnerischer Bauer "
        "mehr aufhalten kann. Besser war Sd1: Schwarz gewinnt kurz darauf mit Sxc3+ einen Bauern.");
    row("quiet move", "capablanca_tartakower", 12, true,
        "Ein ruhiger Zug. Auf Sc6 folgt am besten e4: Der Bauer auf e4 fordert den Bauern auf f5 heraus.");
    row("quiet move in a lost position", "byrne_fischer", 33, true, "Schwarz steht auf Gewinn und setzt am besten mit h5 fort.");
    row("mate", "byrne_fischer", 41, false, "Der Turm auf c2 setzt den König auf c1 matt.");
}

void TestExplanationText::knownMoves()
{
    QFETCH(QString, name);
    QFETCH(int, ply);
    QFETCH(QString, text);
    const AnalyzedGame analyzed = readAnalyzedGame(name);
    QCOMPARE(explanationText(*explainMove(analyzed.game, ply, analyzed.evaluations)), text);
}

// The second search says how it goes on after the played move. The game counts as drawn.
MoveExplanation explainSingle(const char *fen, const char *move, const char *before, const char *after)
{
    const Position start = positionFromFen(fen);
    AnalyzedGame analyzed{Game(start), {}};
    const Game::NodeId id = *analyzed.game.play(*readUci(start, move));
    analyzed.game.setResult(Result::Draw);
    analyzed.evaluations = {readEvaluation(before, start), readEvaluation(after, analyzed.game.node(id).position)};
    return *explainMove(analyzed.game, 1, analyzed.evaluations);
}

void TestExplanationText::missesAndGains_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QString>("move");
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("after");
    QTest::addColumn<QString>("text");
    const auto row = [](const char *title, const char *fen, const char *move, const char *before, const char *after, const char *text) {
        QTest::newRow(title) << QString(fen) << QString(move) << QString(before) << QString(after) << QString(text);
    };
    row("mate in one, but still a mate", "8/8/2pK4/2P4P/4p3/1Q2P1Q1/8/5k2 w - - 0 81", "h5h6", "mate 1 alt mate 1 pv b3d1",
        "mate 2 pv f1e2 g3g2 e2e1 b3b1", "Das Matt ist nicht mehr abzuwenden, es dauert höchstens noch zwei Züge. Mit Dd1# war "
        "sofort Matt möglich.");
    row("slower mate", "7k/8/5K2/8/8/8/8/Q7 w - - 0 1", "a1b1", "mate 2 alt mate 3 pv a1g1 h8h7 g1g7", "mate 3 pv h8g8 b1b8 g8h7",
        "Das Matt ist nicht mehr abzuwenden, es dauert höchstens noch drei Züge. Mit Dg1 ließ sich das Matt in spätestens zwei "
        "Zügen erzwingen.");
    row("faster mate of the opponent", "8/8/8/8/8/2k5/1r6/3K4 w - - 0 1", "d1e1", "mate -8 alt mate -4 pv d1c1", "mate -4 pv c3d3 e1f1",
        "Danach erzwingt Schwarz mit Kd3 das Matt in spätestens vier Zügen. Mit Kc1 ließ sich das schnelle Matt verhindern.");
    row("last piece taken with stalemate", "7k/7P/5Kn1/8/8/8/PP6/8 w - - 0 40", "f6g6", "cp 800 alt cp 800 pv a2a4 g6h4 a4a5 h4f3",
        "cp 0", "Patt: Schwarz hat keinen legalen Zug mehr, die Partie endet remis. Damit ist der Gewinn weg. Besser war a4, auf Sh4 "
        "folgt dann a5.");
    row("promotion", "6k1/5ppp/8/8/8/8/2p2PPP/5NK1 w - - 0 1", "f1d2", "cp 200 alt cp -900 pv f1e3 g8f8 e3c2 f8e7",
        "cp -900 pv h7h5 h2h4 c2c1q d2f1 c1c5 f1e3", "Nach h5 verwandelt Schwarz kurz darauf mit c1=D+ einen Bauern. Besser war "
        "Se3: Weiß gewinnt kurz darauf mit Sxc2 einen Bauern.");
}

void TestExplanationText::missesAndGains()
{
    QFETCH(QString, fen);
    QFETCH(QString, move);
    QFETCH(QString, before);
    QFETCH(QString, after);
    QFETCH(QString, text);
    QCOMPARE(explanationText(explainSingle(qPrintable(fen), qPrintable(move), qPrintable(before), qPrintable(after))), text);
}

// 1. f3 e5 2. g4 allows mate at once, although an evaluation error could still call it theory.
void TestExplanationText::atMostThreeSentencesForTheory()
{
    MoveExplanation explanation = *explainMove(readAnalyzedGame("opera").game, 30, readAnalyzedGame("opera").evaluations);
    explanation.moveClass = MoveClass::Theory;
    explanation.opening = Opening{};
    const QString text = explanationText(explanation);
    QCOMPARE(text.count(QStringLiteral(". ")), 2);
    QVERIFY(!text.contains("theorie"));
}

void TestExplanationText::summaries()
{
    const AnalyzedGame opera = readAnalyzedGame("opera");
    QCOMPARE(summaryText(opera.game, *summarize(opera.game, opera.evaluations)),
             "Der entscheidende Moment war 9… b5 von Schwarz: Danach stand Weiß bis zum Ende auf Gewinn. Weiß blieb ohne "
             "Fehler.");

    using Kind = GameSummary::KeyMoment::Kind;
    using Problem = GameSummary::Problem;
    GameSummary summary;
    summary.keyMoment = {Kind::Turn, 19, Color::White};
    QCOMPARE(summaryText(opera.game, summary), "Ab 10. Sxb5 stand Weiß bis zum Ende auf Gewinn.");
    summary.keyMoment = {Kind::MissedWin, 18, Color::Black};
    QCOMPARE(summaryText(opera.game, summary),
             "Der entscheidende Moment war 9… b5: Davor stand Schwarz auf Gewinn, danach nicht mehr.");
    summary.keyMoment.reset();
    QCOMPARE(summaryText(opera.game, summary), QString());
    const std::pair<Problem, const char *> problems[] = {
        {Problem::LostMaterial, "Mit drei Zügen ging unnötig Material verloren."},
        {Problem::MissedMaterial, "Drei Gelegenheiten, Material zu gewinnen, blieben ungenutzt."},
        {Problem::MissedMate, "Ein erzwungenes Matt blieb drei Mal ungenutzt."},
        {Problem::KingInDanger, "Drei Züge brachten den eigenen König in Gefahr."},
        {Problem::SlowDevelopment, "Drei Züge gingen für die Entwicklung verloren."}};
    for (const auto &[problem, text] : problems) {
        summary.black = {.moves = 20, .weakMoves = 5, .problem = problem, .problemCount = 3};
        QCOMPARE(summaryText(opera.game, summary), QStringLiteral("Das häufigste Problem von Schwarz: %1").arg(text));
    }
}

QTEST_GUILESS_MAIN(TestExplanationText)
#include "tst_explanation_text.moc"
