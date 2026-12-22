// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"

#include "core/notation/uci.h"

#include <QTest>

#include <algorithm>

using namespace core;

class TestPosition : public QObject
{
    Q_OBJECT

private slots:
    void startPosition();
    void rejectsIllegalMoves();
    void castling();
    void castlingForbidden_data();
    void castlingForbidden();
    void enPassant();
    void enPassantExposesKing();
    void promotion();
    void counters();
    void manyQuietMoves();
    void invalidSquare();
    void doubleCheckByPromotion();
    void ending_data();
    void ending();
};

static Position play(Position position, std::initializer_list<const char *> moves)
{
    for (const char *text : moves) {
        const std::optional<Move> move = readUci(position, text);
        if (!move)
            qFatal("Impossible move in test: %s", text);
        position = *position.after(*move);
    }
    return position;
}

void TestPosition::startPosition()
{
    const Position start;
    QCOMPARE(start.fen(), std::string("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
    QVERIFY(start.sideToMove() == Color::White);
    QVERIFY(start.pieceAt(Square::at(3, 0)) == (Piece{Color::White, PieceType::Queen}));
    QVERIFY(start.pieceAt(Square::at(1, 7)) == (Piece{Color::Black, PieceType::Knight}));
    QVERIFY(!start.pieceAt(Square::at(4, 3)));
    QVERIFY(start.kingSquare(Color::White) == Square::at(4, 0));
    QVERIFY(start.kingSquare(Color::Black) == Square::at(4, 7));
    QVERIFY(!start.inCheck());
}

void TestPosition::rejectsIllegalMoves()
{
    const Position start;
    const Square e2 = Square::at(4, 1);
    QVERIFY(!start.after({e2, Square::at(4, 4)}));
    QVERIFY(!start.after({e2, e2}));
    QVERIFY(!start.after({Square::at(4, 6), Square::at(4, 4)}));
    QVERIFY(!start.after({Square::at(4, 3), Square::at(4, 4)}));
    QVERIFY(!start.after({e2, Square::at(4, 3), PieceType::Queen}));
    QCOMPARE(start.fen(), Position().fen());

    // The pinned knight must not move.
    QVERIFY(!readUci(positionFromFen("4k3/8/8/8/4r3/8/4N3/4K3 w - - 0 1"), "e2c3"));
}

void TestPosition::castling()
{
    const Position both = positionFromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    QCOMPARE(play(both, {"e1g1"}).fen(), std::string("r3k2r/8/8/8/8/8/8/R4RK1 b kq - 1 1"));
    QCOMPARE(play(both, {"e1c1"}).fen(), std::string("r3k2r/8/8/8/8/8/8/2KR3R b kq - 1 1"));
    QCOMPARE(play(both, {"a1b1", "e8g8"}).fen(), std::string("r4rk1/8/8/8/8/8/8/1R2K2R w K - 2 2"));
    QCOMPARE(play(both, {"h1g1", "e8c8"}).fen(), std::string("2kr3r/8/8/8/8/8/8/R3K1R1 w Q - 2 2"));
    // Capturing the rook removes the rights of both sides.
    QCOMPARE(play(both, {"h1h8"}).fen(), std::string("r3k2R/8/8/8/8/8/8/R3K3 b Qq - 0 1"));
    QCOMPARE(play(both, {"e1e2"}).fen(), std::string("r3k2r/8/8/8/8/8/4K3/R6R b kq - 1 1"));
}

void TestPosition::castlingForbidden_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("move");
    QTest::newRow("in check") << QByteArray("4k3/8/8/8/4r3/8/8/4K2R w K - 0 1") << QByteArray("e1g1");
    QTest::newRow("through check") << QByteArray("4k3/8/8/8/5r2/8/8/4K2R w K - 0 1") << QByteArray("e1g1");
    QTest::newRow("into check") << QByteArray("4k3/8/8/8/6r1/8/8/4K2R w K - 0 1") << QByteArray("e1g1");
    QTest::newRow("piece in between") << QByteArray("4k3/8/8/8/8/8/8/RN2K3 w Q - 0 1") << QByteArray("e1c1");
    QTest::newRow("no right") << QByteArray("4k3/8/8/8/8/8/8/R3K3 w - - 0 1") << QByteArray("e1c1");
}

void TestPosition::castlingForbidden()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, move);
    QVERIFY(!readUci(positionFromFen(fen.toStdString()), move.toStdString()));
    // When castling queenside, b1 may be attacked.
    QVERIFY(readUci(positionFromFen("1r2k3/8/8/8/8/8/8/R3K3 w Q - 0 1"), "e1c1"));
}

void TestPosition::enPassant()
{
    const Position ready = play(Position(), {"e2e4", "a7a6", "e4e5", "d7d5"});
    QCOMPARE(ready.fen(), std::string("rnbqkbnr/1pp1pppp/p7/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3"));
    QCOMPARE(play(ready, {"e5d6"}).fen(), std::string("rnbqkbnr/1pp1pppp/p2P4/8/8/8/PPPP1PPP/RNBQKBNR b KQkq - 0 3"));
    // Only possible immediately
    QVERIFY(!readUci(play(ready, {"h2h3", "h7h6"}), "e5d6"));
}

void TestPosition::enPassantExposesKing()
{
    // Both pawns leave the fifth rank, which would expose the king to the rook.
    const Position position = play(positionFromFen("8/3p4/8/K1P4r/8/8/8/4k3 b - - 0 1"), {"d7d5"});
    QVERIFY(!readUci(position, "c5d6"));
    QCOMPARE(position.fen(), std::string("8/8/8/K1Pp3r/8/8/8/4k3 w - - 0 2"));
}

void TestPosition::promotion()
{
    const Position position = positionFromFen("1r5k/P7/8/8/8/8/8/K7 w - - 5 40");
    const std::vector<Move> moves = position.legalMoves();
    const auto fromA7 = [](const Move &move) { return move.from == Square::at(0, 6); };
    QCOMPARE(std::count_if(moves.begin(), moves.end(), fromA7), 8);
    QVERIFY(!position.after({Square::at(0, 6), Square::at(0, 7)}));
    QVERIFY(!position.after({Square::at(0, 6), Square::at(0, 7), PieceType::King}));
    QCOMPARE(play(position, {"a7b8n"}).fen(), std::string("1N5k/8/8/8/8/8/8/K7 b - - 0 40"));
}

void TestPosition::counters()
{
    const Position position = play(Position(), {"g1f3", "g8f6", "b1c3"});
    QCOMPARE(position.halfmoveClock(), 3);
    QCOMPARE(position.fullmoveNumber(), 2);
    QCOMPARE(play(position, {"e7e5"}).halfmoveClock(), 0);
    QCOMPARE(play(position, {"f6e4", "c3e4"}).halfmoveClock(), 0);

    // The library cannot count beyond 255.
    const Position high = play(positionFromFen("4k3/8/8/8/8/8/8/R3K3 w - - 255 400"), {"e1e2", "e8e7"});
    QCOMPARE(high.halfmoveClock(), 257);
    QCOMPARE(high.fullmoveNumber(), 401);
}

void TestPosition::manyQuietMoves()
{
    Position position;
    for (int i = 0; i < 75; ++i)
        position = play(position, {"g1f3", "g8f6", "f3g1", "f6g8"});
    QCOMPARE(position.halfmoveClock(), 300);
}

void TestPosition::invalidSquare()
{
    QVERIFY(!Position().pieceAt(Square{64}));
    QVERIFY(!Position().pieceAt(Square{200}));
    QVERIFY(!Position().after({Square{200}, Square{201}}));
}

void TestPosition::doubleCheckByPromotion()
{
    // Reachable double checks by pieces of the same type must stay possible.
    for (const char *fen : {"3nk3/4P3/8/8/8/8/8/K3Q3 w - - 0 1", "3nk3/4P3/8/8/8/8/8/K3R3 w - - 0 1"}) {
        for (const char *move : {"e7d8q", "e7d8r"}) {
            const Position check = play(positionFromFen(fen), {move});
            QVERIFY(check.inCheck());
            QCOMPARE(positionFromFen(check.fen()).fen(), check.fen());
            for (const Move &escape : check.legalMoves())
                QVERIFY(escape.from == check.kingSquare(Color::Black));
        }
    }
}

void TestPosition::ending_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<int>("ending");
    const auto add = [](const char *name, const char *fen, Ending ending) {
        QTest::newRow(name) << QByteArray(fen) << static_cast<int>(ending);
    };
    add("starting position", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", Ending::None);
    add("fool's mate", "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", Ending::Checkmate);
    add("check, not mate", "rnb1kbnr/pppp1ppp/8/4p3/7q/5P2/PPPPP1PP/RNBQKBNR w KQkq - 1 3", Ending::None);
    add("stalemate", "7k/5Q2/8/8/8/8/8/K7 b - - 0 1", Ending::Stalemate);
    add("only en passant helps", "7k/5Q2/8/8/pP6/P7/8/7K b - b3 0 1", Ending::None);
    add("stalemate without en passant", "7k/5Q2/8/8/pP6/P7/8/7K b - - 0 1", Ending::Stalemate);

    add("K vs. K", "8/8/4k3/8/8/3K4/8/8 w - - 0 1", Ending::InsufficientMaterial);
    add("KB vs. K", "8/8/4k3/8/8/3KB3/8/8 w - - 0 1", Ending::InsufficientMaterial);
    add("K vs. KN", "8/8/4kn2/8/8/3K4/8/8 w - - 0 1", Ending::InsufficientMaterial);
    add("bishops on the same color", "8/8/4kb2/8/8/3KB3/8/8 w - - 0 1", Ending::InsufficientMaterial);
    add("bishops on both colors", "8/8/4k1b1/8/8/3KB3/8/8 w - - 0 1", Ending::None);
    add("three bishops on one color", "8/8/4kb2/8/3B4/3K4/5B2/8 w - - 0 1", Ending::InsufficientMaterial);
    add("KNN vs. K", "8/8/4k3/8/8/3KNN2/8/8 w - - 0 1", Ending::None);
    add("KN vs. KN", "8/8/4kn2/8/8/3KN3/8/8 w - - 0 1", Ending::None);
    add("KB vs. KN", "8/8/4kn2/8/8/3KB3/8/8 w - - 0 1", Ending::None);
    add("KP vs. K", "8/8/4k3/8/8/3KP3/8/8 w - - 0 1", Ending::None);
    add("KR vs. K", "8/8/6k1/8/8/3KR3/8/8 w - - 0 1", Ending::None);
    add("KQ vs. K", "8/8/6k1/8/8/3KQ3/8/8 w - - 0 1", Ending::None);

    add("50 moves", "8/8/6k1/8/8/3KR3/8/8 w - - 100 90", Ending::None);
    add("almost 75 moves", "8/8/6k1/8/8/3KR3/8/8 b - - 149 90", Ending::None);
    add("75 moves", "8/8/6k1/8/8/3KR3/8/8 w - - 150 90", Ending::SeventyFiveMoves);
    add("mate precedes 75 moves", "R6k/8/6K1/8/8/8/8/8 b - - 150 120", Ending::Checkmate);
}

void TestPosition::ending()
{
    QFETCH(QByteArray, fen);
    QTEST(static_cast<int>(positionFromFen(fen.toStdString()).ending()), "ending");
}

QTEST_APPLESS_MAIN(TestPosition)
#include "tst_position.moc"
