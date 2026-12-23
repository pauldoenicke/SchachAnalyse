// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"
#include "core/evaluation/game_review.h"
#include "core/notation/pgn_reader.h"

#include <QTest>

using namespace core;

namespace {

Game gameFrom(std::string_view moves)
{
    const PgnContent content = readPgn(moves);
    if (content.games.size() != 1)
        qFatal("Invalid PGN in test: %s", std::string(moves).c_str());
    return content.games.front();
}

QString nameAfter(std::string_view moves)
{
    const Game game = gameFrom(moves);
    const std::optional<Opening> opening = openingAt(game, game.mainLine().back());
    if (!opening)
        return {};
    return QString::fromUtf8(opening->eco.data(), opening->eco.size()) + ' '
        + QString::fromUtf8(opening->name.data(), opening->name.size());
}

} // namespace

class TestOpeningBook : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void namesOpenings_data();
    void namesOpenings();
    void knowsPositionsOnTheWay();
    void doesNotNameOtherPositions();
};

// Building the table is the only slow part. Here it gets its own time in the output.
void TestOpeningBook::initTestCase()
{
    QVERIFY(isTheory(gameFrom("1. e4 *").node(1).position));
}

void TestOpeningBook::namesOpenings_data()
{
    QTest::addColumn<QByteArray>("moves");
    QTest::addColumn<QString>("name");
    QTest::newRow("first volume") << QByteArray("1. Nh3 *") << "A00 Amar Opening";
    QTest::newRow("Opera Game") << QByteArray("1. e4 e5 2. Nf3 d6 *") << "C41 Philidor Defense";
    QTest::newRow("last name on the way") << QByteArray("1. e4 e5 2. Nf3 d6 3. h4 h5 4. a4 *") << "C41 Philidor Defense";
    QTest::newRow("Queen's Gambit") << QByteArray("1. d4 d5 2. c4 *") << "D06 Queen's Gambit";
    QTest::newRow("same position, other moves") << QByteArray("1. c4 d5 2. d4 *") << "D06 Queen's Gambit";
    QTest::newRow("transposition after leaving the list")
        << QByteArray("1. Nf3 d5 2. Ng1 Nf6 3. d4 Ng8 4. c4 *") << "D06 Queen's Gambit";
    QTest::newRow("last volume") << QByteArray("1. d4 Nf6 2. c4 e6 3. g3 *") << "E00 Catalan Opening";
    QTest::newRow("custom start in the list")
        << QByteArray("[SetUp \"1\"]\n[FEN \"rnbqkbnr/ppp2ppp/3p4/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3\"]\n\n*")
        << "C41 Philidor Defense";
    QTest::newRow("moves after a custom start")
        << QByteArray("[SetUp \"1\"]\n[FEN \"rnbqkbnr/ppp2ppp/3p4/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3\"]\n\n1. h4 h5 *")
        << "C41 Philidor Defense";
    QTest::newRow("no move") << QByteArray("[Event \"Test\"]\n\n*") << "";
}

void TestOpeningBook::namesOpenings()
{
    QFETCH(QByteArray, moves);
    QFETCH(QString, name);
    QCOMPARE(nameAfter(moves.toStdString()), name);
}

void TestOpeningBook::knowsPositionsOnTheWay()
{
    // Between Amar Opening (1. Nh3) and its Paris Gambit (1. Nh3 d5 2. g3 e5 3. f4)
    const Game game = gameFrom("1. Nh3 d5 2. g3 e5 *");
    const Position &position = game.node(game.mainLine().back()).position;
    QVERIFY(isTheory(position));
    QVERIFY(!findOpening(position));
}

void TestOpeningBook::doesNotNameOtherPositions()
{
    QVERIFY(!isTheory(Position()));
    QVERIFY(!isTheory(positionFromFen("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1")));
    // The pieces of 1. d4 d5 2. c4, but White to move
    QVERIFY(!isTheory(positionFromFen("rnbqkbnr/ppp1pppp/8/3p4/2PP4/8/PP2PPPP/RNBQKBNR w KQkq - 0 3")));
}

QTEST_GUILESS_MAIN(TestOpeningBook)
#include "tst_opening_book.moc"
