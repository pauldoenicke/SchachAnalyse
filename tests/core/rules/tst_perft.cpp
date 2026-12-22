// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"

#include <QTest>

using namespace core;

class TestPerft : public QObject
{
    Q_OBJECT

private slots:
    void perft_data();
    void perft();
};

static quint64 countLeaves(const Position &position, int depth)
{
    const std::vector<Move> moves = position.legalMoves();
    if (depth == 1)
        return moves.size();
    quint64 count = 0;
    for (const Move &move : moves)
        count += countLeaves(*position.after(move), depth - 1);
    return count;
}

void TestPerft::perft_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<int>("depth");
    QTest::addColumn<quint64>("leaves");

    const auto add = [](const char *name, const char *fen, int depth, quint64 leaves) {
        QTest::newRow(name) << QByteArray(fen) << depth << leaves;
    };
    // https://www.chessprogramming.org/Perft_Results
    add("starting position", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609);
    add("Kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -", 4, 4085603);
    add("position 3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 6, 11030083);
    add("position 4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 5, 15833292);
    add("position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487);
    add("position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594);

    // Collection by Martin Sedlak, https://talkchess.com/viewtopic.php?p=511315
    // Left out: 8/5bk1/8/2Pp4/8/1K6/8/8 w - d6, which readFen rejects. The white king would already have been in
    // check before d7-d5.
    add("en passant gives check", "8/8/1k6/2b5/2pP4/8/5K2/8 b - d3 0 1", 6, 1440467);
    add("kingside castling with check", "5k2/8/8/8/8/8/8/4K2R w K - 0 1", 6, 661072);
    add("queenside castling with check", "3k4/8/8/8/8/8/8/R3K3 w Q - 0 1", 6, 803711);
    add("castling rights", "r3k2r/1b4bq/8/8/8/8/7B/R3K2R w KQkq - 0 1", 4, 1274206);
    add("castling prevented", "r3k2r/8/3Q4/8/8/5q2/8/R3K2R b KQkq - 0 1", 4, 1720476);
    add("promotion out of check", "2K2r2/4P3/8/8/8/8/8/3k4 w - - 0 1", 6, 3821001);
    add("discovered check", "8/8/1P2K3/8/2n5/1q6/8/5k2 b - - 0 1", 5, 1004658);
    add("promotion gives check", "4k3/1P6/8/8/8/8/K7/8 w - - 0 1", 6, 217342);
    add("underpromotion", "8/P1k5/K7/8/8/8/8/8 w - - 0 1", 6, 92683);
    add("stalemate", "K1k5/8/P7/8/8/8/8/8 w - - 0 1", 6, 2217);
    add("stalemate and mate", "8/k1P5/8/1K6/8/8/8/8 w - - 0 1", 7, 567584);
    add("double check", "8/8/2k5/5q2/5n2/8/5K2/8 b - - 0 1", 4, 23527);
}

void TestPerft::perft()
{
    QFETCH(QByteArray, fen);
    QFETCH(int, depth);
    QTEST(countLeaves(positionFromFen(fen.toStdString()), depth), "leaves");
}

QTEST_APPLESS_MAIN(TestPerft)
#include "tst_perft.moc"
