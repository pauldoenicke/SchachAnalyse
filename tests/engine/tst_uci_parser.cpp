// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/analysis_collector.h"
#include "engine/uci/line_splitter.h"
#include "engine/uci/uci_parser.h"

#include <QTest>

namespace {

SearchLine lineFrom(const QString &text)
{
    return UciParser::searchLine(text).value();
}

const QString startFen = Position().fen;
const QString blackToMove = QStringLiteral("8/8/8/8/8/4k3/4p3/4K3 b - - 0 1");

} // namespace

class TestUciParser : public QObject
{
    Q_OBJECT

private slots:
    void splitsLines();
    void dropsTooLongLines();
    void readsSearchLine();
    void readsOptions();
    void readsBestMove();
    void convertsScoreForWhite_data();
    void convertsScoreForWhite();
    void collectsVariations();
    void collectsFewerMovesThanVariations();
    void ignoresBounds();
};

void TestUciParser::splitsLines()
{
    LineSplitter splitter;
    QCOMPARE(splitter.add("uci"), QStringList());
    QCOMPARE(splitter.add("ok\r\nready"), QStringList{"uciok"});
    QCOMPARE(splitter.add("ok\n\nx\n"), (QStringList{"readyok", "", "x"}));
}

void TestUciParser::dropsTooLongLines()
{
    LineSplitter splitter;
    const QByteArray half(LineSplitter::maximumLength / 2 + 1, 'a');
    QCOMPARE(splitter.add(half), QStringList());
    QCOMPARE(splitter.add(half), QStringList());
    QCOMPARE(splitter.add(half + "\nuciok\n"), QStringList{"uciok"});
    const QByteArray longest(LineSplitter::maximumLength, 'a');
    QCOMPARE(splitter.add(longest + "\n"), QStringList{QString::fromUtf8(longest)});
}

void TestUciParser::readsSearchLine()
{
    const SearchLine line = lineFrom("info depth 24 seldepth 33 multipv 2 score cp -38 lowerbound "
                                     "nodes 5000000000 nps 753711 hashfull 245 tbhits 0 time 1000 "
                                     "pv e2e4 e7e8q");
    QCOMPARE(line.depth, 24);
    QCOMPARE(line.selectiveDepth, 33);
    QCOMPARE(line.index, 2);
    QCOMPARE(line.isMate, false);
    QCOMPARE(line.score, -38);
    QCOMPARE(line.isBound, true);
    QCOMPARE(line.nodes, 5000000000u);
    QCOMPARE(line.nodesPerSecond, 753711u);
    QCOMPARE(line.moves, (QStringList{"e2e4", "e7e8q"}));

    // This is how Stockfish reports a position in which the game is over.
    const SearchLine mated = lineFrom("info depth 0 score mate 0");
    QCOMPARE(mated.isMate, true);
    QCOMPARE(mated.moves, QStringList());

    QCOMPARE(UciParser::searchLine("info depth 20 currmove e2e4 currmovenumber 1").has_value(), false);
}

void TestUciParser::readsOptions()
{
    EngineLimits limits;
    UciParser::readOption("option name Threads type spin default 1 min 1 max 1024", limits);
    UciParser::readOption("option name Hash type spin default 16 min 1 max 33554432", limits);
    UciParser::readOption("option name MultiPV type spin default 1 min 1 max 256", limits);
    UciParser::readOption("option name Clear Hash type button", limits);
    UciParser::readOption("option name MultiPV type spin default 1 min 9 max 2", limits);
    QCOMPARE(limits.threads.maximum, 1024);
    QCOMPARE(limits.hashMb.maximum, 33554432);
    QCOMPARE(limits.multiPv.maximum, 256);

    const EngineIdentity identity = UciParser::identity("Stockfish 19 Lite WASM");
    QCOMPARE(identity.name, "Stockfish");
    QCOMPARE(identity.version, "19 Lite WASM");
}

void TestUciParser::readsBestMove()
{
    QCOMPARE(UciParser::bestMove("bestmove e2e4 ponder e7e5"), "e2e4");
    QCOMPARE(UciParser::bestMove("bestmove (none)"), QString());
    QCOMPARE(UciParser::bestMove("bestmove e2"), std::nullopt);
    QCOMPARE(UciParser::bestMove("bestmove"), std::nullopt);
}

void TestUciParser::convertsScoreForWhite_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QStringList>("moves");
    QTest::addColumn<QString>("line");
    QTest::addColumn<Score>("expected");

    const QStringList none;
    const QStringList oneMove{"e2e4"};
    QTest::newRow("White to move") << startFen << none << "score cp 50" << Score(Centipawns{50});
    QTest::newRow("Black to move") << blackToMove << none << "score cp 50" << Score(Centipawns{-50});
    QTest::newRow("Black after one move") << startFen << oneMove << "score cp 50" << Score(Centipawns{-50});
    QTest::newRow("White after a move by Black") << blackToMove << oneMove << "score cp 50" << Score(Centipawns{50});
    QTest::newRow("White mates") << startFen << none << "score mate 3" << Score(Mate{3, true});
    QTest::newRow("White gets mated") << startFen << none << "score mate -2" << Score(Mate{2, false});
    QTest::newRow("Black mates") << blackToMove << none << "score mate 3" << Score(Mate{3, false});
    QTest::newRow("Black gets mated") << blackToMove << none << "score mate -2" << Score(Mate{2, true});
    QTest::newRow("White is mated") << startFen << none << "score mate 0" << Score(Mate{0, false});
    QTest::newRow("Black is mated") << blackToMove << none << "score mate 0" << Score(Mate{0, true});
}

void TestUciParser::convertsScoreForWhite()
{
    QFETCH(QString, fen);
    QFETCH(QStringList, moves);
    QFETCH(QString, line);
    QFETCH(Score, expected);

    AnalysisCollector collector({fen, moves}, 1);
    const std::optional<Analysis> analysis = collector.add(lineFrom("info depth 1 " + line + " pv e2e4"));
    QVERIFY(analysis);
    QVERIFY(analysis->variations.constFirst().score == expected);
}

void TestUciParser::collectsVariations()
{
    AnalysisCollector collector({}, 2);
    QVERIFY(!collector.add(lineFrom("info depth 7 seldepth 9 multipv 1 score cp 30 nodes 10 pv e2e4")));
    const auto analysis = collector.add(lineFrom("info depth 7 seldepth 8 multipv 2 score cp 20 nodes 11 pv d2d4"));
    QVERIFY(analysis);
    QCOMPARE(analysis->depth, 7);
    QCOMPARE(analysis->selectiveDepth, 9);
    QCOMPARE(analysis->nodes, 11u);
    QCOMPARE(analysis->variations.size(), 2);
    QCOMPARE(analysis->variations.at(1).moves, QStringList{"d2d4"});

    // If the first line of a snapshot is missing, the last complete one counts.
    QVERIFY(!collector.add(lineFrom("info depth 8 multipv 2 score cp 90 pv d2d4")));
    QCOMPARE(collector.finish().depth, 7);
}

void TestUciParser::collectsFewerMovesThanVariations()
{
    AnalysisCollector collector({}, 3);
    QVERIFY(!collector.add(lineFrom("info depth 1 multipv 1 score cp 30 pv e2e4")));
    QVERIFY(!collector.add(lineFrom("info depth 1 multipv 2 score cp 20 pv d2d4")));
    // The next depth shows that there are only two.
    const auto first = collector.add(lineFrom("info depth 2 multipv 1 score cp 30 pv e2e4"));
    QVERIFY(first);
    QCOMPARE(first->depth, 1);
    QCOMPARE(first->variations.size(), 2);
    const auto second = collector.add(lineFrom("info depth 2 multipv 2 score cp 20 pv d2d4"));
    QVERIFY(second);
    QCOMPARE(second->depth, 2);
}

void TestUciParser::ignoresBounds()
{
    AnalysisCollector collector({}, 1);
    QVERIFY(collector.add(lineFrom("info depth 7 score cp 30 pv e2e4")));
    QVERIFY(!collector.add(lineFrom("info depth 8 score cp 90 lowerbound pv d2d4")));
    const Analysis last = collector.finish();
    QCOMPARE(last.depth, 7);
    QVERIFY(last.variations.constFirst().score == Score(Centipawns{30}));
}

QTEST_APPLESS_MAIN(TestUciParser)
#include "tst_uci_parser.moc"
