// SPDX-License-Identifier: GPL-3.0-or-later
#include "../../core/coach/analyzed_game.h"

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
        "Der Zug folgt weiter der Eröffnungstheorie. Der Läufer auf g4 fesselt den Springer auf f3 an die Dame auf d1.");
    row("mistake", "opera", 6, false,
        "Der Zug wehrt das drohende Matt durch Dxf7# ab. Die beste Antwort ist Db3: Weiß bedroht jetzt den Bauern auf f7 "
        "und den Bauern auf b7 zugleich. Besser war Df6: Die Dame auf f6 deckt den Bauern auf f7 und pariert damit den "
        "Angriff.");
    row("sacrifice", "opera", 10, true,
        "Weiß opfert den Springer auf b5 und steht auch dann auf Gewinn, wenn Schwarz annimmt.");
    row("allowed mate", "opera", 15, false,
        "Der Springer schlägt den Läufer auf d7 und beendet damit das Schach. Danach erzwingt Weiß mit Db8+ das Matt in "
        "spätestens 2 Zügen. Dxd7 hätte das erzwungene Matt vermieden.");
    row("blunder", "immortal", 18, true,
        "Der Läufer auf d6 übt Druck auf den Läufer auf c5 aus. Der Turm auf a1 ist nicht gedeckt, Schwarz gewinnt mit "
        "Dxa1+ einen Turm. Besser war Te1: Weiß opfert den Turm auf g1 und steht auch dann auf Gewinn, wenn Schwarz "
        "annimmt.");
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

void TestExplanationText::summaries()
{
    const AnalyzedGame opera = readAnalyzedGame("opera");
    QCOMPARE(summaryText(opera.game, *summarize(opera.game, opera.evaluations)),
             "Der entscheidende Moment war 9… b5 von Schwarz: Danach stand Weiß bis zum Ende auf Gewinn. Weiß blieb ohne "
             "Fehler. Das häufigste Problem von Schwarz: Mit 2 Zügen ging unnötig Material verloren.");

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
        {Problem::LostMaterial, "Mit 3 Zügen ging unnötig Material verloren."},
        {Problem::MissedMaterial, "3 Gelegenheiten, Material zu gewinnen, blieben ungenutzt."},
        {Problem::MissedMate, "Ein erzwungenes Matt blieb 3 Mal ungenutzt."},
        {Problem::KingInDanger, "3 Züge brachten den eigenen König in Gefahr."},
        {Problem::SlowDevelopment, "3 Züge gingen für die Entwicklung verloren."}};
    for (const auto &[problem, text] : problems) {
        summary.black = {.moves = 20, .weakMoves = 5, .problem = problem, .problemCount = 3};
        QCOMPARE(summaryText(opera.game, summary), QStringLiteral("Das häufigste Problem von Schwarz: %1").arg(text));
    }
}

QTEST_GUILESS_MAIN(TestExplanationText)
#include "tst_explanation_text.moc"
