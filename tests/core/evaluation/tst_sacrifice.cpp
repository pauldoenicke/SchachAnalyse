// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"
#include "core/evaluation/sacrifice.h"
#include "core/notation/uci.h"

#include <QTest>

using namespace core;

class TestSacrifice : public QObject
{
    Q_OBJECT

private slots:
    void recognizesOffers_data();
    void recognizesOffers();
    void recognizesShams_data();
    void recognizesShams();
    void countsMaterial();
};

void TestSacrifice::recognizesOffers_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("move");
    QTest::addColumn<bool>("offers");

    // Opera Game
    QTest::newRow("knight for two pawns")
        << QByteArray("rn2kb1r/p3qppp/2p2n2/1p2p1B1/2B1P3/1QN5/PPP2PPP/R3K2R w KQkq - 0 10") << QByteArray("c3b5") << true;
    QTest::newRow("exchanges on d7 that end even")
        << QByteArray("3rkb1r/p2nqppp/5n2/1B2p1B1/4P3/1Q6/PPP2PPP/2KR3R w k - 3 13") << QByteArray("d1d7") << false;
    QTest::newRow("queen") << QByteArray("4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 0 16")
                           << QByteArray("b3b8") << true;

    QTest::newRow("exchange for a knight") << QByteArray("6k1/1p3ppp/2n5/8/8/8/5PPP/2R3K1 w - - 0 1") << QByteArray("c1c6") << true;
    QTest::newRow("even trade") << QByteArray("6k1/1p3ppp/2n5/8/B7/8/5PPP/6K1 w - - 0 1") << QByteArray("a4c6") << false;
    QTest::newRow("unprotected piece is captured") << QByteArray("6k1/5ppp/2n5/8/8/8/5PPP/2R3K1 w - - 0 1") << QByteArray("c1c6") << false;
    QTest::newRow("protected piece attacked by its equal")
        << QByteArray("6k1/5ppp/5n2/8/4P3/2N5/5PPP/6K1 w - - 0 1") << QByteArray("c3d5") << false;
    QTest::newRow("pawn") << QByteArray("rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2") << QByteArray("f2f4") << false;
    QTest::newRow("trade that costs a pawn")
        << QByteArray("6k1/3r1ppp/8/3n4/8/2N5/3P1PPP/6K1 w - - 0 1") << QByteArray("c3d5") << false;
    QTest::newRow("another piece is left hanging")
        << QByteArray("6k1/5ppp/8/8/1p6/2N5/5PPP/3R2K1 w - - 0 1") << QByteArray("d1d8") << false;
    QTest::newRow("another piece is left hanging without check")
        << QByteArray("r5k1/5ppp/8/8/1p6/2N5/5PPP/3R2K1 w - - 0 1") << QByteArray("d1d7") << true;
    QTest::newRow("counterattack on a more valuable piece that can be taken")
        << QByteArray("q5k1/6pp/8/1p6/2N5/8/6PP/R5K1 w - - 0 1") << QByteArray("a1a8") << false;
    QTest::newRow("capture is illegal, the pawn is pinned")
        << QByteArray("4k3/8/4p3/8/8/2N5/8/4R1K1 w - - 0 1") << QByteArray("c3d5") << false;
    // The new queen costs no piece. If a rook is taken on the way, it does.
    QTest::newRow("promotion is allowed") << QByteArray("6k1/5pp1/8/8/8/5Q2/p5PP/6K1 w - - 0 1") << QByteArray("h2h3") << false;
    QTest::newRow("promotion with capture is allowed")
        << QByteArray("6k1/5pp1/8/8/8/8/p5PP/1R4K1 w - - 0 1") << QByteArray("h2h3") << true;
    QTest::newRow("own pawn is lost after its promotion")
        << QByteArray("1r4k1/P4ppp/8/8/8/8/5PPP/6K1 w - - 0 1") << QByteArray("a7a8q") << false;
    QTest::newRow("only legal move") << QByteArray("6k1/5ppp/8/8/8/3Q4/5PPP/4r1K1 w - - 0 1") << QByteArray("d3f1") << false;
    // A fork by a pawn: one of the two knights is lost anyway.
    QTest::newRow("piece cannot be saved")
        << QByteArray("6k1/5ppp/8/8/3p4/2N1N3/5PPP/6K1 w - - 0 1") << QByteArray("e3d5") << false;
}

void TestSacrifice::recognizesOffers()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, move);
    QFETCH(bool, offers);
    const Position position = positionFromFen(fen.toStdString());
    const std::optional<Move> played = readUci(position, move.toStdString());
    QVERIFY(played);
    QCOMPARE(offersPiece(position, *played), offers);
}

void TestSacrifice::recognizesShams_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("move");
    QTest::addColumn<QByteArrayList>("line");
    QTest::addColumn<bool>("regains");

    // Bxf7+ Kxf7 Ne5+ wins the bishop on g4 back.
    const QByteArray fork("rn1qkbnr/ppp2ppp/8/8/2B1P1b1/3P1N2/PPP2PPP/RNBQK2R w KQkq - 0 5");
    QTest::newRow("fork") << fork << QByteArray("c4f7") << QByteArrayList{"e8f7", "f3e5", "f7e8", "e5g4"} << true;
    QTest::newRow("material stays away") << fork << QByteArray("c4f7") << QByteArrayList{"e8f7", "f3d4", "g4d1"} << false;
    // Opera Game, 10. Nxb5 cxb5 11. Bxb5+ Kd8 12. Bxf6: the bishop on f6 can be taken back.
    QTest::newRow("line ends in the middle of an exchange")
        << QByteArray("rn2kb1r/p3qppp/2p2n2/1p2p1B1/2B1P3/1QN5/PPP2PPP/R3K2R w KQkq - 0 10") << QByteArray("c3b5")
        << QByteArrayList{"c6b5", "c4b5", "e8d8", "g5f6"} << false;
    QTest::newRow("offer is declined") << fork << QByteArray("c4f7") << QByteArrayList{"e8e7", "f7g8", "h8g8"} << false;
    // The best defense in the Opera Game trades queens first and takes the knight later.
    QTest::newRow("offer is accepted later")
        << QByteArray("rn2kb1r/p3qppp/2p2n2/1p2p1B1/2B1P3/1QN5/PPP2PPP/R3K2R w KQkq - 0 10") << QByteArray("c3b5")
        << QByteArrayList{"e7b4", "b3b4", "f8b4", "c2c3", "c6b5"} << false;
    // Byrne - Fischer 1956, 17... Be6: White takes the knight, but the queen was offered.
    QTest::newRow("a smaller piece is taken instead")
        << QByteArray("r3r1k1/pp3pbp/1qp3p1/2B5/2BP2b1/Q1n2N2/P4PPP/3R1K1R b - - 3 17") << QByteArray("g4e6")
        << QByteArrayList{"a3c3", "b6c5", "c3b3", "e6c4", "b3c4"} << false;
    // Legal's mate: Black takes the knight, not the queen.
    QTest::newRow("queen is refused")
        << QByteArray("rn1qkbnr/ppp2p1p/3p2p1/4p3/2B1P1b1/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 0 5") << QByteArray("f3e5")
        << QByteArrayList{"d6e5", "d1g4", "g8f6"} << false;
    QTest::newRow("no line known") << fork << QByteArray("c4f7") << QByteArrayList{} << false;
    QTest::newRow("impossible line") << fork << QByteArray("c4f7") << QByteArrayList{"a1a8"} << false;
}

void TestSacrifice::recognizesShams()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, move);
    QFETCH(QByteArrayList, line);
    QFETCH(bool, regains);
    const Position position = positionFromFen(fen.toStdString());
    const std::optional<Move> played = readUci(position, move.toStdString());
    QVERIFY(played);
    std::vector<Move> moves;
    std::optional<Position> current = position.after(*played);
    for (const QByteArray &text : line) {
        const std::optional<Move> next = readUci(*current, text.toStdString());
        moves.push_back(next.value_or(Move{}));
        if (!next)
            break;
        current = current->after(*next);
    }
    QCOMPARE(regainsMaterial(position, *played, moves), regains);
}

void TestSacrifice::countsMaterial()
{
    const auto gain = [](std::string_view fen, std::string_view move) {
        const Position position = positionFromFen(fen);
        return materialGain(position, readUci(position, move).value());
    };
    QCOMPARE(gain("6k1/5ppp/2n5/8/8/8/5PPP/2R3K1 w - - 0 1", "c1c6"), 3);
    QCOMPARE(gain("6k1/1p3ppp/2n5/8/8/8/5PPP/2R3K1 w - - 0 1", "c1c6"), -2);
    QCOMPARE(gain("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7a8q"), 8);
    QCOMPARE(gain("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2", "e5d6"), 1);
}

QTEST_GUILESS_MAIN(TestSacrifice)
#include "tst_sacrifice.moc"
