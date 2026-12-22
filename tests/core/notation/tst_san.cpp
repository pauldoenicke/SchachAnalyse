// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"

#include "core/notation/san.h"
#include "core/notation/uci.h"

#include <QTest>

using namespace core;

class TestSan : public QObject
{
    Q_OBJECT

private slots:
    void writes_data();
    void writes();
    void readsTolerantly_data();
    void readsTolerantly();
    void rejects_data();
    void rejects();
    void illegalMoveHasNoSan();
};

// Own positions for the rules in the PGN standard, 8.2.3
void TestSan::writes_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("uci");
    QTest::addColumn<QByteArray>("san");
    const auto add = [](const char *san, const char *uci, const char *fen) {
        QTest::newRow(san) << QByteArray(fen) << QByteArray(uci) << QByteArray(san);
    };
    add("e4", "e2e4", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    add("Nf3", "g1f3", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    add("exd6", "e5d6", "rnbqkbnr/1pp1pppp/p7/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3");
    add("O-O", "e1g1", "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    add("O-O-O", "e8c8", "r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1");
    add("O-O+", "e1g1", "5k2/8/8/8/8/8/8/4K2R w K - 0 1");
    add("Qh4#", "d8h4", "rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2");
    add("bxa8=Q+", "b7a8q", "r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1");
    add("b8=N", "b7b8n", "r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1");
    // The examples from https://en.wikipedia.org/wiki/Algebraic_notation_(chess)#Disambiguating_moves
    add("Rce8", "c8e8", "2R3R1/8/k7/8/8/8/8/4K3 w - - 0 1");
    add("R2a4", "a2a4", "r7/8/8/4k3/8/8/r7/4K3 b - - 0 1");
    add("Bge5", "g7e5", "4k3/6b1/8/8/8/2b5/8/7K b - - 0 1");
    add("Qh3f1", "h3f1", "8/2k5/8/8/8/5Q1Q/8/1K5Q w - - 0 1");
    // The other knight is pinned and therefore does not count.
    add("Ne2", "g1e2", "4k3/8/8/8/1b6/2N5/8/4K1N1 w - - 0 1");
}

void TestSan::writes()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, uci);
    QFETCH(QByteArray, san);
    const Position position = positionFromFen(fen.toStdString());
    const std::optional<Move> move = readUci(position, uci.toStdString());
    QVERIFY(move);
    QCOMPARE(writeSan(position, *move), san.toStdString());
    QVERIFY(readSan(position, san.toStdString()).move == move);
}

void TestSan::readsTolerantly_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("san");
    QTest::addColumn<QByteArray>("uci");
    const auto add = [](const char *san, const char *uci, const char *fen) {
        QTest::newRow(san) << QByteArray(fen) << QByteArray(san) << QByteArray(uci);
    };
    const char *start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    add("e4!?", "e2e4", start);
    add("Nf3$14", "g1f3", start);
    add("Nf3!$1", "g1f3", start);
    add("Nf3+", "g1f3", start);
    add("Nxf3", "g1f3", start);
    add("Ngf3", "g1f3", start);
    add("Ng1-f3", "g1f3", start);
    add("e2-e4", "e2e4", start);
    add("e2e4", "e2e4", start);
    add("Pe4", "e2e4", start);
    const char *castling = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";
    add("0-0", "e1g1", castling);
    add("0-0-0", "e1c1", castling);
    add("o-o-o!", "e1c1", castling);
    add("Qh4", "d8h4", "rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2");
    const char *promotion = "r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1";
    add("bxa8Q", "b7a8q", promotion);
    add("ba8=r", "b7a8r", promotion);
    add("b7b8q", "b7b8q", promotion);
    const char *enPassant = "rnbqkbnr/1pp1pppp/p7/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3";
    add("exd6e.p.", "e5d6", enPassant);
    add("ed6", "e5d6", enPassant);
}

void TestSan::readsTolerantly()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, san);
    const SanResult result = readSan(positionFromFen(fen.toStdString()), san.toStdString());
    QCOMPARE(static_cast<int>(result.error), static_cast<int>(SanError::None));
    QTEST(QByteArray::fromStdString(writeUci(*result.move)), "uci");
}

void TestSan::rejects_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("san");
    QTest::addColumn<int>("error");
    const auto add = [](const char *name, const char *san, SanError error, const char *fen) {
        QTest::newRow(name) << QByteArray(fen) << QByteArray(san) << static_cast<int>(error);
    };
    const char *start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    add("empty", "", SanError::Malformed, start);
    add("only a suffix", "!?", SanError::Malformed, start);
    add("only a NAG", "$1", SanError::Malformed, start);
    add("only a piece", "N", SanError::Malformed, start);
    add("square off the board", "Nf9", SanError::Malformed, start);
    add("text", "hello", SanError::Malformed, start);
    add("null move", "--", SanError::Malformed, start);
    add("not ASCII", "\xE2\x99\x98""f3", SanError::Malformed, start);
    add("too many fields", "Ng1g1f3", SanError::Malformed, start);
    add("not reachable", "Nf4", SanError::Illegal, start);
    add("promotion in the middle of the board", "e4=Q", SanError::Illegal, start);
    add("castling blocked", "O-O", SanError::Illegal, start);
    add("wrong origin", "Nbf3", SanError::Illegal, start);
    add("two knights", "Nd2", SanError::Ambiguous, "4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1");
    add("file is not enough", "Raa3", SanError::Ambiguous, "4k3/8/8/R7/8/8/8/R3K3 w - - 0 1");
    add("queens in a triangle", "Qhf1", SanError::Ambiguous, "8/2k5/8/8/8/5Q1Q/8/1K5Q w - - 0 1");
    add("promotion piece missing", "b8", SanError::Ambiguous, "r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1");
    add("promotion to king", "b8=K", SanError::Illegal, "r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1");
    add("castling as king move", "Kg1", SanError::Illegal, "4k3/8/8/8/8/8/8/4K2R w K - 0 1");
}

void TestSan::rejects()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, san);
    const SanResult result = readSan(positionFromFen(fen.toStdString()), san.toStdString());
    QVERIFY(!result.move);
    QTEST(static_cast<int>(result.error), "error");
}

void TestSan::illegalMoveHasNoSan()
{
    QCOMPARE(writeSan(Position(), {Square::at(4, 1), Square::at(4, 4)}), std::string());
}

QTEST_APPLESS_MAIN(TestSan)
#include "tst_san.moc"
