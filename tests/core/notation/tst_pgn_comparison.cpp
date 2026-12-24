// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_comparison.h"
#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"

#include <QTest>

using namespace core;

// Decides whether a file may be replaced by what was read from it.
class TestPgnComparison : public QObject
{
    Q_OBJECT

private slots:
    void everythingIsKept_data();
    void everythingIsKept();
    void lossIsNoticed_data();
    void lossIsNoticed();
    void everyMissingWordIsNoticed();

private:
    static bool survives(const std::string &text)
    {
        const PgnContent content = readPgn(text);
        return content.games.size() == 1 && content.issues.empty() && keepsEverything(text, writePgn(content.games.front()));
    }
};

void TestPgnComparison::everythingIsKept_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::newRow("plain") << QByteArray("1. e4 e5 *");
    QTest::newRow("Chess.com") << QByteArray("[Event \"Live Chess\"]\n[Result \"1-0\"]\n[Link \"https://www.chess.com/game/live/1\"]\n\n"
                                             "1. e4 {[%clk 0:03:01.1]} 1... e5 {[%clk 0:03:00]} 1-0\n");
    QTest::newRow("Lichess") << QByteArray("[Event \"Rated\"]\n[Result \"*\"]\n[UTCDate \"2024.01.02\"]\n\n"
                                           "1. e4 { [%eval 0.18] [%clk 0:01:00] } 1... e5?! { [%eval 0.3] [%clk 0:01:00] } { Inaccuracy. c5 was best. } (1... c5 2. Nf3) 2. Nf3 *");
    QTest::newRow("glyphs and other notation") << QByteArray("1. e2-e4! e7e5 $14 2. Ng1f3!? N Nc6 3. Bc4 Bc5 4. 0-0 *");
    QTest::newRow("quotes") << QByteArray("[Event \"\\\"x\\\" \\\\\"]\r\n[SetUp \"1\"]\r\n[FEN \"4k3/8/8/8/8/8/8/4K2R w K - 0 1\"]\r\n\r\n1. O-O {a\r\nb} *\r\n");
    QTest::newRow("commands without a blank") << QByteArray("1. e4 {[%clk 0:03:01.1][%timestamp 12]} e5 {[%clk 0:03:00][%emt 0:00:02]} *");
    QTest::newRow("other clock times") << QByteArray("1. e4 {[%clk 01:30:00]} e5 {[%clk 0:03:01.10] gut} *");
    QTest::newRow("usual start as FEN") << QByteArray("[SetUp \"1\"]\n[FEN \"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1\"]\n\n1. e4 *");
    QTest::newRow("en passant without a pawn") << QByteArray("[SetUp \"1\"]\n[FEN \"rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1\"]\n\n1... e5 *");
    QTest::newRow("line comment") << QByteArray("{vorher} 1. e4 ; so beginnt es\n e5 ({nur Text}) (1... c5 (1... e6)) *");
}

void TestPgnComparison::everythingIsKept()
{
    QFETCH(QByteArray, text);
    QVERIFY(survives(text.toStdString()));
}

void TestPgnComparison::lossIsNoticed_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::newRow("escaped line") << QByteArray("[Event \"x\"]\n% private\n\n1. e4 e5 *");
    QTest::newRow("escaped line between moves") << QByteArray("1. e4\n%private\n e5 *");
    QTest::newRow("header twice") << QByteArray("[Annotator \"A\"]\n[Annotator \"B\"]\n\n1. e4 e5 *");
    QTest::newRow("unknown result") << QByteArray("[Result \"1-0 (Zeit)\"]\n\n1. e4 e5 *");
    QTest::newRow("other setup") << QByteArray("[SetUp \"0\"]\n\n1. e4 e5 *");
    QTest::newRow("brace in a line comment") << QByteArray("1. e4 ; {a}\n e5 *");
    QTest::newRow("same variation twice") << QByteArray("1. e4 (1. e4 c5) (1. e4 c5) 1... e5 *");
}

void TestPgnComparison::lossIsNoticed()
{
    QFETCH(QByteArray, text);
    const PgnContent content = readPgn(text.toStdString());
    QCOMPARE(content.games.size(), 1);
    // Otherwise the issues would tell already.
    QVERIFY(content.issues.empty());
    QVERIFY(!survives(text.toStdString()));
}

void TestPgnComparison::everyMissingWordIsNoticed()
{
    const std::string text = "[Event \"Ein Turnier\"]\n[White \"Anna\"]\n\n1. e4 $1 {gut und schoen} e5 $6 (1... c5 {auch gut}) 2. Nf3 {[%clk 0:01:00]} *";
    QVERIFY(keepsEverything(text, text));
    QVERIFY(!keepsEverything("1. e4 {[%clk 0:01:00]} *", "1. e4 {[%clk 0:01:01]} *"));
    QVERIFY(!keepsEverything("[FEN \"4k3/8/8/8/8/8/8/4K2R w K - 0 1\"]\n\n*", "[FEN \"4k3/8/8/8/8/8/8/4K2R w - - 0 1\"]\n\n*"));
    for (const std::string word : {"Ein ", "[White \"Anna\"]\n", "$1 ", "gut ", "schoen", "$6 ", "c5 ", "auch ", "Nf3 ", "0:01:00"}) {
        std::string shorter = text;
        shorter.erase(shorter.find(word), word.size());
        QVERIFY2(!keepsEverything(text, shorter), word.c_str());
    }
}

QTEST_APPLESS_MAIN(TestPgnComparison)
#include "tst_pgn_comparison.moc"
