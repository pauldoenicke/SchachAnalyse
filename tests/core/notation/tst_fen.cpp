// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/fen.h"

#include <QTest>

using namespace core;

class TestFen : public QObject
{
    Q_OBJECT

private slots:
    void roundTrip_data();
    void roundTrip();
    void normalizes_data();
    void normalizes();
    void rejects_data();
    void rejects();
    void mostMoves();
};

void TestFen::roundTrip_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::newRow("starting position") << QByteArray("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    // Example from the PGN standard, 16.1.4
    QTest::newRow("after 1. e4 c5 2. Nf3") << QByteArray("rnbqkbnr/pp1ppppp/8/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2");
    QTest::newRow("en passant") << QByteArray("rnbqkbnr/1pp1pppp/p7/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3");
    QTest::newRow("en passant black") << QByteArray("8/8/1k6/2b5/2pP4/8/5K2/8 b - d3 0 1");
    QTest::newRow("single rights") << QByteArray("r3k2r/8/8/8/8/8/8/R3K2R w Kq - 12 34");
    QTest::newRow("nine queens") << QByteArray("QQQQQQQQ/4Q3/8/k7/8/8/8/K7 b - - 0 80");
    QTest::newRow("large counters") << QByteArray("8/8/6k1/8/8/3KR3/8/8 w - - 9999 9999");
}

void TestFen::roundTrip()
{
    QFETCH(QByteArray, fen);
    const FenResult result = readFen(fen.toStdString());
    QCOMPARE(static_cast<int>(result.error), static_cast<int>(FenError::None));
    QCOMPARE(result.position->fen(), fen.toStdString());
}

void TestFen::normalizes_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("expected");
    const QByteArray start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    QTest::newRow("without counters") << QByteArray("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq -") << start;
    QTest::newRow("without move number") << QByteArray("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0") << start;
    QTest::newRow("move 0") << QByteArray("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 0") << start;
    QTest::newRow("white space") << QByteArray("  rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR\tw  qkQK - 0 1\r\n") << start;
    QTest::newRow("en passant without capturing pawn")
        << QByteArray("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1")
        << QByteArray("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
}

void TestFen::normalizes()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, expected);
    const FenResult result = readFen(fen.toStdString());
    QVERIFY(result.position);
    QCOMPARE(result.position->fen(), expected.toStdString());
}

void TestFen::rejects_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<int>("error");
    const auto add = [](const char *name, const char *fen, FenError error) {
        QTest::newRow(name) << QByteArray(fen) << static_cast<int>(error);
    };
    add("empty", "", FenError::WrongFieldCount);
    add("only pieces", "4k3/8/8/8/8/8/8/4K3", FenError::WrongFieldCount);
    add("too many fields", "4k3/8/8/8/8/8/8/4K3 w - - 0 1 2", FenError::WrongFieldCount);
    add("seven ranks", "4k3/8/8/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("nine ranks", "4k3/8/8/8/8/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("rank too short", "4k3/8/8/7/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("rank too long", "4k3/8/8/8p/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("number too large", "4k3/8/8/9/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("rank with 5 and 5", "4k3/8/8/55/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("unknown piece", "4k3/8/8/3x4/8/8/8/4K3 w - - 0 1", FenError::InvalidPlacement);
    add("no white king", "4k3/8/8/8/8/8/8/8 w - - 0 1", FenError::MissingKing);
    add("no black king", "8/8/8/8/8/8/8/4K3 w - - 0 1", FenError::MissingKing);
    add("two white kings", "4k3/8/8/8/8/8/8/K3K3 w - - 0 1", FenError::TooManyKings);
    add("two black kings", "k3k3/8/8/8/8/8/8/4K3 w - - 0 1", FenError::TooManyKings);
    add("pawn on rank 8", "P3k3/8/8/8/8/8/8/4K3 w - - 0 1", FenError::PawnOnLastRank);
    add("pawn on rank 1", "4k3/8/8/8/8/8/8/4K2p w - - 0 1", FenError::PawnOnLastRank);
    add("nine pawns", "4k3/8/8/8/8/P7/PPPPPPPP/4K3 w - - 0 1", FenError::TooManyPieces);
    add("ten queens", "QQQQQQQQ/QQ6/8/k7/8/8/8/K7 b - - 0 1", FenError::TooManyPieces);
    add("two queens and eight pawns", "4k3/8/8/8/8/8/PPPPPPPP/QQ2K3 w - - 0 1", FenError::TooManyPieces);
    add("side to move", "4k3/8/8/8/8/8/8/4K3 x - - 0 1", FenError::InvalidSideToMove);
    add("unknown castling", "4k3/8/8/8/8/8/8/4K2R w X - 0 1", FenError::InvalidCastling);
    add("duplicate right", "4k3/8/8/8/8/8/8/4K2R w KK - 0 1", FenError::InvalidCastling);
    add("Chess960", "4k3/8/8/8/8/8/8/4K2R w H - 0 1", FenError::Chess960Castling);
    add("rook missing", "4k3/8/8/8/8/8/8/4K3 w K - 0 1", FenError::ImpossibleCastling);
    add("rook misplaced", "r3k3/8/8/8/8/8/8/4K3 w k - 0 1", FenError::ImpossibleCastling);
    add("rook of the other color", "4k3/8/8/8/8/8/8/4K2r b K - 0 1", FenError::ImpossibleCastling);
    add("king misplaced", "4k3/8/8/8/8/8/8/R4K2 w Q - 0 1", FenError::ImpossibleCastling);
    add("en passant not a square", "4k3/8/8/8/8/8/8/4K3 w - z9 0 1", FenError::InvalidEnPassant);
    add("en passant too long", "4k3/8/8/8/8/8/8/4K3 w - e66 0 1", FenError::InvalidEnPassant);
    add("en passant wrong rank", "4k3/8/8/3pP3/8/8/8/4K3 w - d3 0 1", FenError::ImpossibleEnPassant);
    add("en passant without pawn", "4k3/8/8/4P3/8/8/8/4K3 w - d6 0 1", FenError::ImpossibleEnPassant);
    add("en passant square occupied", "4k3/8/3n4/3pP3/8/8/8/4K3 w - d6 0 1", FenError::ImpossibleEnPassant);
    add("en passant pawn has not moved", "4k3/3p4/8/3pP3/8/8/8/4K3 w - d6 0 1", FenError::ImpossibleEnPassant);
    // If the king was already in check before the double step, that step cannot have happened.
    add("en passant exposes the king", "8/5bk1/8/2Pp4/8/1K6/8/8 w - d6 0 1", FenError::ImpossibleEnPassant);
    add("en passant with check before the step", "8/8/8/1k6/3Pp3/8/8/4KQ2 b - d3 0 1", FenError::ImpossibleEnPassant);
    add("counter not a number", "4k3/8/8/8/8/8/8/4K3 w - - x 1", FenError::InvalidCounter);
    add("counter negative", "4k3/8/8/8/8/8/8/4K3 w - - -1 1", FenError::InvalidCounter);
    add("counter huge", "4k3/8/8/8/8/8/8/4K3 w - - 0 99999999999999999999", FenError::InvalidCounter);
    add("king can be captured", "4k3/8/8/8/8/8/8/4RK2 w - - 0 1", FenError::OpponentInCheck);
    add("adjacent kings", "8/8/8/3kK3/8/8/8/8 w - - 0 1", FenError::OpponentInCheck);
    add("three checks", "4k3/8/3N4/8/B7/8/8/K3R3 b - - 0 1", FenError::ImpossibleCheck);
    add("two knights give check", "4k3/8/3N1N2/8/3r4/8/8/7K b - - 0 1", FenError::ImpossibleCheck);
    add("two pawns give check", "8/8/4k3/3P1P2/8/8/8/7K b - - 0 1", FenError::ImpossibleCheck);
    add("two diagonal checks", "8/8/4k3/8/2B3Q1/8/8/7K b - - 0 1", FenError::ImpossibleCheck);
}

void TestFen::rejects()
{
    QFETCH(QByteArray, fen);
    const FenResult result = readFen(fen.toStdString());
    QVERIFY(!result.position);
    QTEST(static_cast<int>(result.error), "error");
}

void TestFen::mostMoves()
{
    // Position by Nenad Petrović, 1964. There are never more than 218 moves, see
    // https://www.chessprogramming.org/Chess_Position
    const FenResult result = readFen("R6R/3Q4/1Q4Q1/4Q3/2Q4Q/Q4Q2/pp1Q4/kBNN1KB1 w - - 0 1");
    QVERIFY(result.position);
    QCOMPARE(result.position->legalMoves().size(), std::size_t(218));
}

QTEST_APPLESS_MAIN(TestFen)
#include "tst_fen.moc"
