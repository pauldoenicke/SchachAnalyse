// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"

#include "core/game/game.h"
#include "core/notation/pgn_reader.h"
#include "core/notation/san.h"

#include <QTest>

#include <sstream>

using namespace core;

class TestGame : public QObject
{
    Q_OBJECT

private slots:
    void headers();
    void mainLineAndVariations();
    void exploringAfterTheLastMove();
    void extendingKeepsPlayedMoveFirst();
    void rejectsIllegalMoves();
    void repetition();
    void repetitionNeedsSameSideToMove();
    void repetitionNeedsSameRights();
    void repetitionNeedsSameEnPassant();
    void repetitionInVariation();
    void fiftyAndSeventyFiveMoves();
    void noMovesAfterTheEnd();
    void finished_data();
    void finished();
    void finishedByResult();
    void abandonedGameIsFinished();
    void checkmateInVariationDoesNotFinish();
    void importedGameFinished_data();
    void importedGameFinished();
};

static const char *const kStartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
// Leads back to the same position.
static const char *const kKnightDance = "Nf3 Nf6 Ng1 Ng8 ";

static Move moveFrom(const Position &position, const std::string &san)
{
    const SanResult result = readSan(position, san);
    if (!result.move)
        qFatal("Impossible move in test: %s", san.c_str());
    return *result.move;
}

static void play(Game &game, const std::string &moves)
{
    std::istringstream words(moves);
    for (std::string san; words >> san;)
        game.record(moveFrom(game.node(game.mainLine().back()).position, san));
}

static Game played(const char *fen, const std::string &moves)
{
    Game game(positionFromFen(fen));
    play(game, moves);
    return game;
}

static Game::NodeId last(const Game &game)
{
    return game.mainLine().back();
}

static std::string repeated(const std::string &text, int times)
{
    std::string result;
    while (times-- > 0)
        result += text;
    return result;
}

void TestGame::headers()
{
    Game game;
    QCOMPARE(game.header("White"), std::string_view());
    game.setHeader("White", "Anna");
    game.setHeader("Black", "Ben");
    game.setHeader("White", "Carla");
    QCOMPARE(game.header("White"), std::string_view("Carla"));
    QCOMPARE(game.headers().size(), std::size_t(2));
    QVERIFY(game.result() == Result::Open);
}

void TestGame::mainLineAndVariations()
{
    Game game;
    play(game, "e4 e5");
    const Game::NodeId e4 = game.mainLine()[1];
    const Game::NodeId e5 = game.mainLine()[2];
    const Position &afterE4 = game.node(e4).position;

    const std::optional<Game::NodeId> c5 = game.explore(e4, moveFrom(afterE4, "c5"));
    QVERIFY(c5);
    QCOMPARE(game.explore(e4, moveFrom(afterE4, "c5")), c5);
    QCOMPARE(game.explore(e4, moveFrom(afterE4, "e5")), e5);
    QCOMPARE(game.node(e4).children, (std::vector<Game::NodeId>{e5, *c5}));
    QCOMPARE(game.node(*c5).parent, e4);

    play(game, "Nf3");
    QCOMPARE(game.mainLine().size(), std::size_t(4));
    QCOMPARE(game.node(last(game)).parent, e5);
}

void TestGame::exploringAfterTheLastMove()
{
    Game game;
    play(game, "e4");
    const Game::NodeId e4 = last(game);
    const std::optional<Game::NodeId> c5 = game.explore(e4, moveFrom(game.node(e4).position, "c5"));
    QVERIFY(c5);
    QCOMPARE(last(game), e4);

    play(game, "e5");
    QCOMPARE(game.node(e4).children, (std::vector<Game::NodeId>{last(game), *c5}));
}

void TestGame::extendingKeepsPlayedMoveFirst()
{
    Game game;
    play(game, "e4 e5");
    const Game::NodeId e4 = game.mainLine()[1];
    const Position &afterE4 = game.node(e4).position;
    const std::optional<Game::NodeId> c5 = game.extend(e4, moveFrom(afterE4, "c5"));
    QCOMPARE(game.node(e4).children, (std::vector<Game::NodeId>{last(game), *c5}));
    QVERIFY(game.node(last(game)).played);
    QVERIFY(!game.node(*c5).played);

    // Inside a variation, the new move goes first.
    const Game::NodeId nc3 = *game.explore(*c5, moveFrom(game.node(*c5).position, "Nc3"));
    const Game::NodeId nf3 = *game.extend(*c5, moveFrom(game.node(*c5).position, "Nf3"));
    QCOMPARE(game.node(*c5).children, (std::vector<Game::NodeId>{nf3, nc3}));
    QCOMPARE(game.extend(*c5, moveFrom(game.node(*c5).position, "Nc3")), nc3);
    QCOMPARE(game.node(*c5).children, (std::vector<Game::NodeId>{nc3, nf3}));
}

void TestGame::rejectsIllegalMoves()
{
    Game game;
    const Move illegal{Square::at(4, 1), Square::at(4, 4)};
    QVERIFY(!game.play(illegal));
    QVERIFY(!game.explore(Game::kStart, illegal));
    QCOMPARE(game.mainLine().size(), std::size_t(1));
    QVERIFY(game.node(Game::kStart).children.empty());
}

void TestGame::repetition()
{
    const DrawClaims none;
    const DrawClaims threefold{false, true};
    Game game;
    play(game, kKnightDance);
    QCOMPARE(game.drawClaimsAt(last(game)), none);
    play(game, "Nf3 Nf6 Ng1");
    QCOMPARE(game.drawClaimsAt(last(game)), none);
    play(game, "Ng8"); // for the third time
    QCOMPARE(game.drawClaimsAt(last(game)), threefold);
    QVERIFY(game.endingAt(last(game)) == Ending::None);
    play(game, kKnightDance);
    QCOMPARE(game.drawClaimsAt(last(game)), threefold);
    play(game, "Nf3 Nf6 Ng1");
    QVERIFY(game.endingAt(last(game)) == Ending::None);
    play(game, "Ng8"); // for the fifth time
    QVERIFY(game.endingAt(last(game)) == Ending::FivefoldRepetition);
    QCOMPARE(game.drawClaimsAt(last(game)), none);
}

void TestGame::repetitionNeedsSameSideToMove()
{
    // The same squares three times, but black is to move the second time.
    Game game = played("4k3/8/8/8/8/8/8/R3K3 w - - 0 1", "Ra2 Ke7 Ra3 Ke8 Ra1 Ke7 Ra2 Kd8 Ra1 Ke8");
    QVERIFY(!game.drawClaimsAt(last(game)).threefoldRepetition);
}

void TestGame::repetitionNeedsSameRights()
{
    // The rook move loses the castling right, so the first position does not count.
    Game game = played("4k3/8/8/8/8/8/8/4K2R w K - 0 1", repeated("Rg1 Ke7 Rh1 Ke8 ", 2));
    QVERIFY(!game.drawClaimsAt(last(game)).threefoldRepetition);
    play(game, "Rg1 Ke7 Rh1 Ke8");
    QVERIFY(game.drawClaimsAt(last(game)).threefoldRepetition);
}

void TestGame::repetitionNeedsSameEnPassant()
{
    const std::string kings = "Ke7 Ke2 Ke8 Ke1 ";
    // The first time, capturing en passant is possible, afterwards it is not.
    Game possible = played("4k3/8/8/8/1p6/8/P7/4K3 w - - 0 1", "a4 " + repeated(kings, 2));
    QVERIFY(!possible.drawClaimsAt(last(possible)).threefoldRepetition);
    play(possible, kings);
    QVERIFY(possible.drawClaimsAt(last(possible)).threefoldRepetition);

    const Game impossible = played("4k3/8/8/8/2p5/8/P7/4K3 w - - 0 1", "a4 " + repeated(kings, 2));
    QVERIFY(impossible.drawClaimsAt(last(impossible)).threefoldRepetition);
}

void TestGame::repetitionInVariation()
{
    Game game;
    play(game, repeated(kKnightDance, 2));
    // Repetitions count along the variation, not along the main line.
    Game::NodeId node = game.mainLine()[4];
    for (const char *san : {"Nc3", "Nc6", "Nb1", "Nb8"})
        node = *game.explore(node, moveFrom(game.node(node).position, san));
    QVERIFY(game.drawClaimsAt(node).threefoldRepetition);
    QCOMPARE(game.mainLine().size(), std::size_t(9));

    node = Game::kStart;
    for (const char *san : {"Nc3", "Nc6", "Nb1", "Nb8"})
        node = *game.explore(node, moveFrom(game.node(node).position, san));
    QVERIFY(!game.drawClaimsAt(node).threefoldRepetition);
}

void TestGame::fiftyAndSeventyFiveMoves()
{
    Game fifty = played("4k3/8/8/8/8/8/8/R3K3 w - - 98 80", "Ra2");
    QVERIFY(!fifty.drawClaimsAt(last(fifty)).fiftyMoves);
    play(fifty, "Kd7");
    QCOMPARE(fifty.drawClaimsAt(last(fifty)), (DrawClaims{true, false}));

    Game seventyFive = played("4k3/8/8/8/8/8/8/R3K3 w - - 148 120", "Ra2");
    QVERIFY(seventyFive.endingAt(last(seventyFive)) == Ending::None);
    play(seventyFive, "Kd7");
    QVERIFY(seventyFive.endingAt(last(seventyFive)) == Ending::SeventyFiveMoves);
    QCOMPARE(seventyFive.drawClaimsAt(last(seventyFive)), DrawClaims());
}

void TestGame::noMovesAfterTheEnd()
{
    Game fivefold = played(kStartFen, repeated(kKnightDance, 4));
    Game seventyFive = played("4k3/8/8/8/8/8/8/R3K3 w - - 149 120", "Ra2");
    Game material = played("4k3/8/8/8/8/8/3p4/4K3 w - - 0 1", "Kxd2");
    for (Game *game : {&fivefold, &seventyFive, &material}) {
        const Move move = game->node(last(*game)).position.legalMoves().front();
        QVERIFY(!game->play(move));
        QVERIFY(game->explore(last(*game), move));
        QVERIFY(game->isFinished());
        QVERIFY(game->record(move));
    }
}

// These games have no recorded result, so only the board counts.
void TestGame::finished_data()
{
    QTest::addColumn<QByteArray>("fen");
    QTest::addColumn<QByteArray>("moves");
    QTest::addColumn<bool>("finished");
    const auto add = [](const char *name, const char *fen, const std::string &moves, bool finished) {
        QTest::newRow(name) << QByteArray(fen) << QByteArray::fromStdString(moves) << finished;
    };
    add("without moves", kStartFen, "", false);
    add("open", kStartFen, "e4 e5", false);
    add("only check", kStartFen, "f3 e5 h3 Qh4", false);
    add("fool's mate", kStartFen, "f3 e5 g4 Qh4", true);
    // Morphy vs. Duke Karl and Count Isouard, Paris 1858
    add("Opera Game", kStartFen,
        "e4 e5 Nf3 d6 d4 Bg4 dxe5 Bxf3 Qxf3 dxe5 Bc4 Nf6 Qb3 Qe7 Nc3 c6 Bg5 b5 Nxb5 cxb5 Bxb5 Nbd7 O-O-O Rd8 "
        "Rxd7 Rxd7 Rd1 Qe6 Bxd7 Nxd7 Qb8 Nxb8 Rd8",
        true);
    // Sam Loyd, https://en.wikipedia.org/wiki/Stalemate
    add("stalemate in ten moves", kStartFen,
        "e3 a5 Qh5 Ra6 Qxa5 h5 Qxc7 Rah6 h4 f6 Qxd7 Kf7 Qxb7 Qd3 Qxb8 Qh7 Qxc8 Kg6 Qe6", true);
    add("insufficient material", "4k3/8/8/8/8/8/3p4/4K3 w - - 0 1", "Kxd2", true);
    add("enough material left", "4k3/8/8/8/8/8/3p3P/4K3 w - - 0 1", "Kxd2", false);
    add("threefold, not claimed", kStartFen, repeated(kKnightDance, 2), false);
    add("fourfold, not claimed", kStartFen, repeated(kKnightDance, 3), false);
    add("fivefold", kStartFen, repeated(kKnightDance, 4), true);
    // Whoever plays on regardless has an open game.
    add("continued after fivefold", kStartFen, repeated(kKnightDance, 4) + "e4", false);
    add("50 moves, not claimed", "4k3/8/8/8/8/8/8/R3K3 w - - 99 80", "Ra2", false);
    add("just before 75 moves", "4k3/8/8/8/8/8/8/R3K3 w - - 148 120", "Ra2", false);
    add("75 moves", "4k3/8/8/8/8/8/8/R3K3 w - - 149 120", "Ra2", true);
    add("pawn move at the last moment", "4k3/8/8/8/8/8/P7/R3K3 w - - 149 120", "a4", false);
    // A mere position is not a game, even if it shows mate or a draw.
    add("position with mate", "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3", "", false);
    add("position with stalemate", "7k/5Q2/8/8/8/8/8/K7 b - - 0 1", "", false);
    add("position without material", "4k3/8/8/8/8/8/8/4K3 w - - 0 1", "", false);
    add("mate from a position", "7k/8/6K1/8/8/8/8/R7 w - - 0 1", "Ra8", true);
}

void TestGame::finished()
{
    QFETCH(QByteArray, fen);
    QFETCH(QByteArray, moves);
    QTEST(played(fen.constData(), moves.toStdString()).isFinished(), "finished");
}

void TestGame::finishedByResult()
{
    for (const Result result : {Result::WhiteWins, Result::BlackWins, Result::Draw}) {
        Game empty;
        empty.setResult(result);
        QVERIFY(empty.isFinished());
        Game game = played(kStartFen, "e4");
        game.setResult(result);
        QVERIFY(game.isFinished());
        game.setResult(Result::Open);
        QVERIFY(!game.isFinished());
    }
}

// Nobody will go on with it, although it has no result.
void TestGame::abandonedGameIsFinished()
{
    Game empty;
    empty.markAbandoned();
    QVERIFY(!empty.isFinished()); // a mere position
    Game game = played(kStartFen, "e4 e5");
    game.markAbandoned();
    QVERIFY(game.isFinished());
    QVERIFY(game.result() == Result::Open);
    // As other programs write it
    for (const auto &[text, finished] : {std::pair("Abandoned", true), std::pair("unterminated", false), std::pair("Normal", false),
                                         std::pair("abandoned later", false), std::pair("", false)}) {
        game.setHeader("Termination", text);
        QCOMPARE(game.isFinished(), finished);
    }
}

void TestGame::checkmateInVariationDoesNotFinish()
{
    // Mate in a variation in the middle of the game
    Game game = played(kStartFen, "f3 e5 g4 d5");
    const Game::NodeId g4 = game.mainLine()[3];
    const std::optional<Game::NodeId> mate = game.explore(g4, moveFrom(game.node(g4).position, "Qh4"));
    QVERIFY(game.endingAt(*mate) == Ending::Checkmate);
    QVERIFY(!game.isFinished());

    // Mate that someone merely tries out after the last played move
    Game open = played(kStartFen, "f3 e5 g4");
    const std::optional<Game::NodeId> tried = open.explore(last(open), moveFrom(open.node(last(open)).position, "Qh4"));
    QVERIFY(open.endingAt(*tried) == Ending::Checkmate);
    QVERIFY(!open.isFinished());

    // Conversely, a variation does not reopen a finished game.
    Game finished = played(kStartFen, "f3 e5 g4 Qh4");
    finished.explore(Game::kStart, moveFrom(Position(), "e4"));
    QVERIFY(finished.isFinished());
}

void TestGame::importedGameFinished_data()
{
    QTest::addColumn<QByteArray>("pgn");
    QTest::addColumn<bool>("finished");
    const auto add = [](const char *name, const char *pgn, bool finished) {
        QTest::newRow(name) << QByteArray(pgn) << finished;
    };
    add("white wins", "[Result \"1-0\"]\n\n1. e4 1-0", true);
    add("black wins", "[Result \"0-1\"]\n\n1. e4 0-1", true);
    add("draw", "[Result \"1/2-1/2\"]\n\n1. e4 1/2-1/2", true);
    add("draw as ½-½", "1. e4 \u00bd-\u00bd", true);
    add("open", "[Result \"*\"]\n\n1. e4 *", false);
    add("open with mate", "[Result \"*\"]\n\n1. f3 e5 2. g4 Qh4# *", true);
    add("open with mate in variation", "[Result \"*\"]\n\n1. f3 e5 2. g4 d5 (2... Qh4#) *", false);
    add("open with mate after the last move", "[Result \"*\"]\n\n1. f3 e5 2. g4 (2. g4 Qh4#) *", false);
    add("result only in variation", "[Result \"*\"]\n\n1. e4 e5 (1... c5 1-0) 2. Nf3 *", false);
    add("result only in comment", "1. e4 {1-0} *", false);
    add("result only in the headers", "[Result \"1-0\"]\n\n1. e4", true);
    add("result missing everywhere", "1. e4", false);
    add("contradiction, open at the end", "[Result \"1-0\"]\n\n1. e4 *", false);
    add("contradiction, open in the headers", "[Result \"*\"]\n\n1. e4 1-0", false);
    add("contradicting winners", "[Result \"1-0\"]\n\n1. e4 0-1", false);
    add("contradiction, but mate", "[Result \"1-0\"]\n\n1. f3 e5 2. g4 Qh4# 0-1", true);
    add("forfeit", "[Result \"1-0\"]\n\n1-0", true);
    add("position with result", "[Result \"1-0\"]\n[FEN \"4k3/8/8/8/8/8/8/R3K3 w - - 0 1\"]\n\n1-0", false);
    add("open with explored mate", "[Result \"*\"]\n\n(1. f3 e5 2. g4 Qh4#) *", false);
    add("only a position", "[FEN \"7k/5Q2/8/8/8/8/8/K7 b - - 0 1\"]\n\n*", false);
}

void TestGame::importedGameFinished()
{
    QFETCH(QByteArray, pgn);
    const PgnContent content = readPgn(pgn.toStdString());
    QCOMPARE(content.games.size(), std::size_t(1));
    QTEST(content.games.front().isFinished(), "finished");
}

QTEST_APPLESS_MAIN(TestGame)
#include "tst_game.moc"
