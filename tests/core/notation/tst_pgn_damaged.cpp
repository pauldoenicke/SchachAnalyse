// SPDX-License-Identifier: GPL-3.0-or-later
#include "../same_game.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"

#include <QTest>

using namespace core;

class TestPgnDamaged : public QObject
{
    Q_OBJECT

private slots:
    void reports_data();
    void reports();
    void invalidStartNamesReason();
    void keepsOtherGames();
    void keepsMainLineOfDamagedVariation();
    void contradictoryResult();
    void longDetailIsShortened();
    void tooLong();
    void tooManyMoves();
    void tooManyHeaders();
    void deepVariations();
    void resultInParenthesesOfRejectedGame();
    void hugeNonsense_data();
    void hugeNonsense();
};

static std::string repeated(std::string_view text, std::size_t times)
{
    std::string result;
    result.reserve(text.size() * times);
    while (times-- > 0)
        result += text;
    return result;
}

void TestPgnDamaged::reports_data()
{
    QTest::addColumn<QByteArray>("pgn");
    QTest::addColumn<int>("problem");
    QTest::addColumn<bool>("rejected");
    QTest::addColumn<int>("line");
    QTest::addColumn<int>("column");
    QTest::addColumn<QByteArray>("detail");
    const auto add = [](const char *name, const char *pgn, PgnProblem problem, bool rejected, int line, int column,
                        const char *detail) {
        QTest::newRow(name) << QByteArray(pgn) << static_cast<int>(problem) << rejected << line << column
                            << QByteArray(detail);
    };
    add("not PGN", "Hallo Welt", PgnProblem::MalformedMove, true, 1, 1, "Hallo");
    add("FEN instead of PGN", "4k3/8/8/8/8/8/8/4K3 w - - 0 1", PgnProblem::MalformedMove, true, 1, 1, "k3/8/8/8/8/8/8/4K3");
    add("impossible move", "[Event \"x\"]\n\n1. e4 e5\n2. Nf4 Nc6 *", PgnProblem::IllegalMove, true, 4, 4, "Nf4");
    add("ambiguous move", "1. Nf3 d5 2. d4 e6 3. Nd2 *", PgnProblem::AmbiguousMove, true, 1, 23, "Nd2");
    add("cut off within a move", "1. e4 e5 2. N", PgnProblem::MalformedMove, true, 1, 13, "N");
    add("cut off after a move", "1. e4 e5 2.", PgnProblem::MissingResult, false, 1, 12, "");
    add("null move", "1. e4 -- 2. d4 *", PgnProblem::MalformedMove, true, 1, 7, "--");
    add("null move in variation", "1. e4 e5 (1... -- 2. d4) *", PgnProblem::MalformedMove, false, 1, 16, "--");
    add("wrong move in variation", "1. e4 e5 (1... e4 2. d4 (2. x) 1-0) 2. d4 *", PgnProblem::IllegalMove, false, 1, 16, "e4");
    add("unclosed comment", "1. e4 { und weiter 1... e5 *", PgnProblem::UnclosedComment, true, 1, 7, "");
    add("unclosed comment before the first move", "{ und weiter", PgnProblem::UnclosedComment, true, 1, 1, "");
    add("unclosed comment in variation", "1. e4 (1. x {", PgnProblem::MalformedMove, false, 1, 11, "x");
    add("unclosed variation", "1. e4 (1. d4 d5 *", PgnProblem::UnexpectedResult, false, 1, 17, "*");
    add("extra parenthesis", "1. e4 ) e5 *", PgnProblem::UnexpectedVariationEnd, true, 1, 7, ")");
    add("variation directly in variation", "1. e4 ((1. d4) 1. c4) e5 *", PgnProblem::VariationWithoutMove, false, 1, 8, "(");
    add("NAG too large", "1. e4 $256 *", PgnProblem::UnknownSymbol, false, 1, 7, "256");
    add("NAG without number", "1. e4 $ *", PgnProblem::UnknownSymbol, false, 1, 7, "");
    add("huge NAG", "1. e4 $99999999999999999999 *", PgnProblem::UnknownSymbol, false, 1, 7, "99999999999999999999");
    add("NAG before the move", "[Event \"x\"]\n$1 1. e4 *", PgnProblem::UnknownSymbol, false, 2, 1, "1");
    add("meaningless symbol", "1. e4 += e5 *", PgnProblem::UnknownSymbol, false, 1, 7, "+=");
    add("brace without comment", "1. e4 } e5 *", PgnProblem::UnknownSymbol, false, 1, 7, "}");
    add("unknown annotation", "1. e4!!! e5 *", PgnProblem::UnknownSymbol, false, 1, 4, "e4!!!");
    add("symbol before the first game", ")\n1. e4 *", PgnProblem::UnknownSymbol, false, 1, 1, ")");
    add("header without quotes", "[Event Test]\n\n1. e4 *", PgnProblem::MalformedHeader, false, 1, 1, "[Event Test]");
    add("header without closing quote", "[Event \"Test]\n\n1. e4 *", PgnProblem::MalformedHeader, false, 1, 1, "[Event \"Test]");
    add("header without name", "[\"Test\"]\n\n1. e4 *", PgnProblem::MalformedHeader, false, 1, 1, "[\"Test\"]");
    add("brackets between moves", "1. e4 [foo] e5 2. Nf3\n Nc6 *", PgnProblem::MalformedHeader, true, 1, 7, "[foo]");
    add("open bracket between moves", "1. e4 [%clk 0:01 e5 2. Nf3\n Nc6 *", PgnProblem::MalformedHeader, true, 1, 7,
        "[%clk 0:01 e5 2. Nf3");
    add("moves behind an open header", "[Event \"x\" 1. e4 e5\n2. Nf3 *", PgnProblem::MalformedHeader, true, 1, 1,
        "[Event \"x\" 1. e4 e5");
    add("broken starting position", "[FEN \"4k3]\n\n1. e4 *", PgnProblem::MalformedHeader, true, 1, 1, "[FEN \"4k3]");
    add("broken variant", "[Variant Atomic]\n\n1. e4 *", PgnProblem::MalformedHeader, true, 1, 1, "[Variant Atomic]");
    add("Chess960", "[Event \"x\"]\n[Variant \"Chess960\"]\n\n1. e4 *", PgnProblem::UnsupportedVariant, true, 2, 1, "Chess960");
    add("Crazyhouse", "[Variant \"Crazyhouse\"]\n\n1. e4 e5 2. N@f3 *", PgnProblem::UnsupportedVariant, true, 1, 1, "Crazyhouse");
    add("result missing", "[Event \"x\"]\n[Result \"1-0\"]\n\n1. e4 e5\n", PgnProblem::MissingResult, false, 5, 1, "");
}

void TestPgnDamaged::reports()
{
    QFETCH(QByteArray, pgn);
    QFETCH(bool, rejected);
    const PgnContent content = readPgn(pgn.toStdString());
    QVERIFY(!content.issues.empty());
    const PgnIssue &issue = content.issues.front();
    QTEST(static_cast<int>(issue.problem), "problem");
    QTEST(issue.gameRejected, "rejected");
    QTEST(issue.line, "line");
    QTEST(issue.column, "column");
    QTEST(QByteArray::fromStdString(issue.detail), "detail");
    if (rejected)
        QVERIFY(content.games.empty());
}

void TestPgnDamaged::invalidStartNamesReason()
{
    const PgnContent content = readPgn("[Event \"x\"]\n[FEN \"4k3/8/8/8/8/8/8/8 w - - 0 1\"]\n\n1. e4 *");
    QVERIFY(content.games.empty());
    QCOMPARE(content.issues.size(), std::size_t(1));
    QVERIFY(content.issues[0].problem == PgnProblem::InvalidStartPosition);
    QVERIFY(content.issues[0].fenError == FenError::MissingKing);
    QCOMPARE(content.issues[0].line, 2);
}

void TestPgnDamaged::keepsOtherGames()
{
    const std::string good = "[Event \"gut\"]\n\n1. e4 e5 *\n\n";
    const char *damaged[] = {
        "[Event \"x\"]\n\n1. e4 e6 2. e6 {[Event \"y\"]} (2. d4) 1-0\n\n",
        "[Event \"x\"]\n\n1. e4 { offen\n\n",
        "[Event \"x\"]\n{ offen\n\n",
        "{ offen\n\n",
        "[Event \"x\"]\n\n1. e4 (1. d4 (1. c4\n\n",
        "[Event \"x\"]\n\n1. e4 (1. d4 (1. x (\n\n",
        "[Event \"x\"]\n\n1. e4 ) (1. d4 1-0\n\n",
        "[Event \"x\"]\n[Variant \"Atomic\"]\n\n1. e4 e5 2. Qxf7 1-0\n\n",
        "[FEN \"kaputt\"]\n\n1. e4 *\n\n",
        "[FEN \"kaputt]\n\n1. e4 *\n\n",
        "[Event \"x\n\n1. e4 *\n\n",
        "Hier steht Text ohne Partie.\n\n",
    };
    for (const char *middle : damaged) {
        const PgnContent content = readPgn(good + middle + good);
        QVERIFY2(content.games.size() == 2, middle);
        for (const Game &game : content.games) {
            QCOMPARE(game.header("Event"), std::string_view("gut"));
            QCOMPARE(game.mainLine().size(), std::size_t(3));
        }
        const auto rejected = std::count_if(content.issues.begin(), content.issues.end(),
                                            [](const PgnIssue &issue) { return issue.gameRejected && issue.game == 2; });
        QVERIFY2(rejected == 1, middle);
    }
}

void TestPgnDamaged::keepsMainLineOfDamagedVariation()
{
    const PgnContent content = readPgn("1. e4 e5 (1... c5 2. Nf3 (2. c3 xx (2... d5) {weg}) 2... d6) 2. Nf3 (2. Kd4) *");
    QCOMPARE(content.issues.size(), std::size_t(2));
    QCOMPARE(writePgn(content.games.at(0)),
             std::string("[Result \"*\"]\n\n1. e4 e5 (1... c5 2. Nf3 (2. c3) 2... d6) 2. Nf3 *\n\n"));
}

void TestPgnDamaged::contradictoryResult()
{
    const PgnContent content = readPgn("[Result \"1-0\"]\n\n1. e4 0-1");
    QCOMPARE(content.issues.size(), std::size_t(1));
    QVERIFY(content.issues[0].problem == PgnProblem::ContradictoryResult);
    QVERIFY(content.games.at(0).result() == Result::Open);
}

void TestPgnDamaged::longDetailIsShortened()
{
    // After 40 bytes, the cut would be in the middle of an "ä".
    const PgnContent content = readPgn("x" + repeated("ä", 5000));
    QCOMPARE(content.issues.at(0).detail, "x" + repeated("ä", 19));
}

void TestPgnDamaged::tooLong()
{
    const PgnContent content = readPgn(std::string(kMaxPgnBytes + 1, ' '));
    QVERIFY(content.games.empty());
    QCOMPARE(content.issues.size(), std::size_t(1));
    QVERIFY(content.issues[0].problem == PgnProblem::TextTooLong);
}

void TestPgnDamaged::tooManyMoves()
{
    const PgnContent content = readPgn("1. e4 *\n" + repeated("Nf3 Nf6 Ng1 Ng8 ", kMaxPgnElements / 4) + "*");
    QCOMPARE(content.games.size(), std::size_t(1));
    QVERIFY(content.issues.back().problem == PgnProblem::TooManyElements);
    QVERIFY(content.issues.back().gameRejected);
}

void TestPgnDamaged::tooManyHeaders()
{
    std::string text;
    for (int i = 0; i < 1000; ++i)
        text += "[N" + std::to_string(i) + " \"x\"]\n";
    const PgnContent content = readPgn(text + "\n1. e4 *");
    QCOMPARE(content.games.at(0).headers().size(), std::size_t(kMaxPgnHeaders));
    QCOMPARE(content.issues.size(), std::size_t(1));
    QVERIFY(content.issues[0].problem == PgnProblem::TooManyHeaders);
}

void TestPgnDamaged::deepVariations()
{
    // Black to move is always in the same position, so every level can continue with the next one.
    const std::size_t depth = 50'000;
    const PgnContent content = readPgn("[FEN \"4k3/p7/8/8/8/8/P7/4K3 w - - 0 1\"]\n\n1. Kd1 Kd8 "
                                       + repeated("(Kd7 Ke1 Ke8 Kd1 Kd8 ", depth) + repeated(")", depth) + " 2. a3 *");
    QVERIFY(content.issues.empty());
    QCOMPARE(content.games.at(0).mainLine().size(), std::size_t(4));
    const PgnContent again = readPgn(writePgn(content.games));
    QVERIFY(again.issues.empty());
    QCOMPARE(differenceBetween(content.games[0], again.games.at(0)), QString());
}

void TestPgnDamaged::resultInParenthesesOfRejectedGame()
{
    // The result inside the parentheses does not end the rejected game.
    for (const char *text : {"1. e4 Zz (1. d4 1-0) e5 2. Nf3 *", "1. e4 (1. d4 [x] 1-0) e5 2. Nf3 *",
                             "1. e4 (1. d4 (1. c4 [x] 1-0) 1-0) e5 2. Nf3 *"}) {
        const PgnContent content = readPgn(std::string(text) + " 1. d4 *");
        QCOMPARE(content.issues.size(), std::size_t(1));
        QCOMPARE(content.games.size(), std::size_t(1));
        QCOMPARE(content.games[0].mainLine().size(), std::size_t(2));
    }
}

// With a runtime quadratic in the length, each of these inputs would take far longer than minutes.
void TestPgnDamaged::hugeNonsense_data()
{
    QTest::addColumn<QByteArray>("start");
    QTest::addColumn<QByteArray>("part");
    const auto add = [](const char *name, const char *start, const char *part) {
        QTest::newRow(name) << QByteArray(start) << QByteArray(part);
    };
    add("opening parentheses", "1. e4 ", "(");
    add("closing parentheses", "1. e4 ", ")");
    add("empty variations", "1. e4 ", "()");
    add("opening braces", "", "{");
    add("unclosed comments", "", "{\n[Event \"x\"]\n");
    add("empty comments", "1. e4 ", "{}");
    add("comments with text", "1. e4 ", "{a}");
    add("clocks", "1. e4 ", "{[%clk 0:00:01]}");
    add("square brackets", "", "[");
    add("headers without line break", "", "[A \"b\"]");
    add("quotes", "[A \"", "\"");
    add("unclosed headers", "", "[a \"x]");
    add("glued results", "1. e4 ", "#1-0");
    add("NAGs", "1. e4 ", "$1");
    add("wrong NAGs", "1. e4 ", "$999");
    add("results", "", "* ");
    add("games without moves", "", "[Event \"\"]*");
    add("move numbers", "", "1. ");
    add("digits", "", "1");
    add("letters", "", "a");
    add("exclamation marks", "1. e4 ", "!");
    add("lines", "", "\n%");
    add("null bytes", "1. e4 ", "\\0");
    add("variations with a move", "1. e4 ", "(d4)");
    add("equal variations", "1. e4 ", "(e4 e5)");
}

void TestPgnDamaged::hugeNonsense()
{
    QFETCH(QByteArray, start);
    QFETCH(QByteArray, part);
    std::string unit = part.toStdString();
    if (unit == "\\0")
        unit = std::string(1, '\0');
    const PgnContent content = readPgn(start.toStdString() + repeated(unit, 4 * 1024 * 1024 / unit.size()));
    QVERIFY(content.games.size() + content.issues.size() <= std::size_t(kMaxPgnElements) + 1);
    if (content.games.size() == 1)
        QVERIFY(!writePgn(content.games[0]).empty());
}

QTEST_APPLESS_MAIN(TestPgnDamaged)
#include "tst_pgn_damaged.moc"
