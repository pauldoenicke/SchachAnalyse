// SPDX-License-Identifier: GPL-3.0-or-later
#include "../same_game.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "core/notation/uci.h"

#include <QTest>

using namespace core;
using namespace std::chrono_literals;

class TestPgn : public QObject
{
    Q_OBJECT

private slots:
    void operaGame();
    void chessComFormat();
    void lichessFormat();
    void lichessStudy();
    void variations();
    void repeatedMoveContinuesInVariation();
    void orderOfSharedVariations();
    void clockWithoutBraces();
    void novelty();
    void comments();
    void annotationSymbols();
    void headerEscapes();
    void startPosition();
    void severalGames();
    void gamesWithoutMoves();
    void tolerantDetails();
    void writes();
    void writesExploredMoves();
    void savingNeverFinishesGame();
    void writesDeepVariations();
    void commentLikeHeader();
    void roundTrip_data();
    void roundTrip();
};

static Game onlyGame(const std::string &pgn)
{
    PgnContent content = readPgn(pgn);
    if (content.games.size() != 1 || !content.issues.empty())
        qFatal("PGN in test not cleanly readable: %s", pgn.c_str());
    return std::move(content.games.front());
}

static std::string mainLineOf(const Game &game)
{
    std::string text;
    for (const Game::NodeId id : game.mainLine()) {
        if (id != Game::kStart)
            text += (text.empty() ? "" : " ") + writeUci(*game.node(id).move);
    }
    return text;
}

static const char *const kOperaGame = R"([Event "Paris"]
[Site "Paris FRA"]
[Date "1858.??.??"]
[Round "?"]
[White "Paul Morphy"]
[Black "Duke Karl / Count Isouard"]
[Result "1-0"]

1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7
8. Nc3 c6 9. Bg5 b5 10. Nxb5 cxb5 11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7
14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8# 1-0
)";

// Structured like an export from Chess.com, game and players are invented.
static const char *const kChessCom = R"([Event "Live Chess"]
[Site "Chess.com"]
[Date "2024.02.30"]
[Round "-"]
[White "Muster-Anna"]
[Black "Muster_Ben"]
[Result "0-1"]
[CurrentPosition "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3"]
[Timezone "UTC"]
[ECO "A00"]
[UTCDate "2024.02.30"]
[UTCTime "12:00:00"]
[WhiteElo "400"]
[BlackElo "410"]
[TimeControl "180+2"]
[Termination "Muster_Ben won by checkmate"]
[Link "https://example.org/game/1"]

1. f3 {[%clk 0:03:00.9]} 1... e5 {[%clk 0:03:01]} 2. g4 {[%clk 0:02:58.35]} 2... Qh4# {[%clk 71:59:30]} 0-1
)";

// Structured like an export from Lichess, game and players are invented.
static const char *const kLichess = R"([Event "Rated Blitz game"]
[Site "https://example.org/abcdefgh"]
[Date "2024.02.30"]
[White "muster_anna"]
[Black "muster_ben"]
[Result "0-1"]
[UTCDate "2024.02.30"]
[Variant "Standard"]
[TimeControl "300+0"]
[ECO "A00"]
[Opening "Barnes Opening: Fool's Mate"]
[Termination "Normal"]

1. f3 { [%eval -0.42] [%clk 0:05:00] } 1... e5 { [%eval -0.36] [%clk 0:05:00] } 2. g4?? { (-0.36 → Mate in 1) Checkmate is now unavoidable. } { [%eval #-1] [%clk 0:04:57] } (2. e4 Nc6 3. Nc3) 2... Qh4# { [%clk 0:04:58] } { Black wins by checkmate. } 0-1


)";

void TestPgn::operaGame()
{
    const Game game = onlyGame(kOperaGame);
    QCOMPARE(game.header("White"), std::string_view("Paul Morphy"));
    QCOMPARE(game.header("Date"), std::string_view("1858.??.??"));
    QVERIFY(game.result() == Result::WhiteWins);
    QCOMPARE(game.mainLine().size(), std::size_t(34));
    const Game::NodeId end = game.mainLine().back();
    QCOMPARE(game.node(end).position.fen(), std::string("1n1Rkb1r/p4ppp/4q3/4p1B1/4P3/8/PPP2PPP/2K5 b k - 1 17"));
    QVERIFY(game.endingAt(end) == Ending::Checkmate);
}

void TestPgn::chessComFormat()
{
    const Game game = onlyGame(kChessCom);
    QCOMPARE(game.headers().size(), std::size_t(16)); // Result is stored separately.
    QCOMPARE(mainLineOf(game), std::string("f2f3 e7e5 g2g4 d8h4"));
    const auto clock = [&](std::size_t ply) { return game.node(game.mainLine()[ply]).annotation.clock; };
    QVERIFY(clock(1) == 3min + 900ms);
    QVERIFY(clock(2) == 3min + 1s);
    QVERIFY(clock(3) == 2min + 58s + 350ms);
    QVERIFY(clock(4) == 71h + 59min + 30s);
    QCOMPARE(game.node(game.mainLine()[1]).annotation.comment, std::string());
}

void TestPgn::lichessFormat()
{
    const Game game = onlyGame(kLichess);
    QCOMPARE(mainLineOf(game), std::string("f2f3 e7e5 g2g4 d8h4"));
    const Game::Annotation &g4 = game.node(game.mainLine()[3]).annotation;
    QVERIFY(g4.clock == 4min + 57s);
    QCOMPARE(g4.nags, std::vector<int>{4});
    QCOMPARE(g4.comment,
             std::string("(-0.36 → Mate in 1) Checkmate is now unavoidable. [%eval #-1]"));
    QCOMPARE(game.node(game.mainLine()[2]).children.size(), std::size_t(2));
}

void TestPgn::lichessStudy()
{
    const Game game = onlyGame(R"([Event "Studie: Kapitel 1"]
[Result "*"]
[Variant "From Position"]
[ECO "?"]
[FEN "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"]
[SetUp "1"]

{ Bauernendspiel [%csl Ge4][%cal Ge2e4] }
1. Kd2 $1 { The king leads the way. } (1. e4 $6 { Too early. }) 1... Ke7 *
)");
    QCOMPARE(game.node(Game::kStart).annotation.comment, std::string("Bauernendspiel [%csl Ge4][%cal Ge2e4]"));
    QCOMPARE(mainLineOf(game), std::string("e1d2 e8e7"));
    QCOMPARE(game.node(Game::kStart).children.size(), std::size_t(2));
}

void TestPgn::variations()
{
    const Game game = onlyGame("1. e4 e5 (1... c5 2. Nf3 (2. c3 d5) (2. Nc3) 2... d6) (1... e6) 2. Nf3 *");
    QCOMPARE(mainLineOf(game), std::string("e2e4 e7e5 g1f3"));
    const auto child = [&](Game::NodeId id, std::size_t i) { return game.node(id).children.at(i); };
    const auto uci = [&](Game::NodeId id) { return writeUci(*game.node(id).move); };
    const Game::NodeId e4 = game.mainLine()[1];
    QCOMPARE(game.node(e4).children.size(), std::size_t(3));
    const Game::NodeId c5 = child(e4, 1);
    QCOMPARE(uci(c5), std::string("c7c5"));
    QCOMPARE(uci(child(e4, 2)), std::string("e7e6"));
    QCOMPARE(game.node(c5).children.size(), std::size_t(3));
    QCOMPARE(uci(child(c5, 0)), std::string("g1f3"));
    QCOMPARE(uci(child(child(c5, 0), 0)), std::string("d7d6"));
    QCOMPARE(uci(child(child(c5, 1), 0)), std::string("d7d5"));
    QCOMPARE(uci(child(c5, 2)), std::string("b1c3"));
}

void TestPgn::repeatedMoveContinuesInVariation()
{
    // The variation begins with the same move, but the game still continues with c5.
    const Game game = onlyGame("1. e4 (1. e4 {besser} e5) c5 *");
    QCOMPARE(mainLineOf(game), std::string("e2e4 c7c5"));
    const Game::Node &e4 = game.node(game.mainLine()[1]);
    QCOMPARE(e4.children.size(), std::size_t(2));
    QCOMPARE(writeUci(*game.node(e4.children[1]).move), std::string("e7e5"));
    QCOMPARE(e4.annotation.comment, std::string("besser"));
}

void TestPgn::orderOfSharedVariations()
{
    // The line continues with Nf3, although the inner variation adds c4 first.
    const Game inner = onlyGame("1. e4 (1. d4 d5 (1... d5 2. c4) 2. Nf3) *");
    QCOMPARE(writePgn(inner), std::string("[Result \"*\"]\n\n1. e4 (1. d4 d5 2. Nf3 (2. c4)) *\n\n"));
    // Here the first variation keeps its continuation.
    const Game siblings = onlyGame("1. e4 (1. d4 d5) (1. d4 Nf6 2. c4) *");
    QCOMPARE(writePgn(siblings), std::string("[Result \"*\"]\n\n1. e4 (1. d4 d5 (1... Nf6 2. c4)) *\n\n"));
}

void TestPgn::clockWithoutBraces()
{
    const Game game = onlyGame("1. e4 [%clk 0:01:00] e5 2. Nf3\n Nc6 3. Bb5 a6 *");
    QCOMPARE(mainLineOf(game), std::string("e2e4 e7e5 g1f3 b8c6 f1b5 a7a6"));
    QVERIFY(game.node(game.mainLine()[1]).annotation.clock == 1min);
    // Not a time, so it stays part of the comment.
    for (const char *text : {"[%clk 0:60:00]", "[%clk 0:00:60]", "[%clk 1:00]", "[%clk -1:00:00]", "[%clk 0:00:00.0001]"}) {
        const Game odd = onlyGame("1. e4 {" + std::string(text) + "} *");
        QVERIFY(!odd.node(1).annotation.clock);
        QCOMPARE(odd.node(1).annotation.comment, std::string(text));
    }
}

void TestPgn::novelty()
{
    const Game game = onlyGame("1. e4 e5 N 2. Nf3N Nc6 *");
    QCOMPARE(mainLineOf(game), std::string("e2e4 e7e5 g1f3 b8c6"));
    QCOMPARE(game.node(game.mainLine()[2]).annotation.nags, std::vector<int>{146});
    QCOMPARE(game.node(game.mainLine()[3]).annotation.nags, std::vector<int>{146});
    // A promotion, not a novelty
    const Game promotion = onlyGame("[FEN \"r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1\"]\n\n1. b8N *");
    QCOMPARE(mainLineOf(promotion), std::string("b7b8n"));
}

void TestPgn::comments()
{
    const Game game = onlyGame("{ vorab } 1. e4 {eins} {zwei} ; drei} vier\n"
                               "% This line is not part of the game 1. a3 {\n"
                               "({ statt } 1. d4 { mehrere\nZeilen }) (; nur Text\n) 1... e5 { (1... c5) [x] $1 1-0 } *");
    QCOMPARE(game.node(Game::kStart).annotation.comment, std::string("vorab"));
    const Game::Node &e4 = game.node(game.mainLine()[1]);
    QCOMPARE(e4.annotation.comment, std::string("eins zwei drei) vier nur Text"));
    const Game::Node &d4 = game.node(game.node(Game::kStart).children[1]);
    QCOMPARE(d4.annotation.commentBefore, std::string("statt"));
    QCOMPARE(d4.annotation.comment, std::string("mehrere\nZeilen"));
    QCOMPARE(game.node(game.mainLine()[2]).annotation.comment, std::string("(1... c5) [x] $1 1-0"));

    // A comment after the result belongs to the preceding game.
    const PgnContent two = readPgn("1. e4 1-0 {Aufgabe [%clk 0:00:05]}\n\n[Event \"x\"]\n\n1. d4 *");
    QVERIFY(two.issues.empty());
    QCOMPARE(two.games.size(), std::size_t(2));
    QCOMPARE(two.games[0].node(1).annotation.comment, std::string("Aufgabe"));
    QVERIFY(two.games[0].node(1).annotation.clock == 5s);
    QCOMPARE(two.games[1].node(Game::kStart).annotation.comment, std::string());
}

void TestPgn::annotationSymbols()
{
    const Game game = onlyGame("1. e4! e5? 2. Nf3!! Nc6?? 3. Bb5!? a6?! 4. Ba4 ! $14 $14 $255 *");
    std::vector<std::vector<int>> nags;
    for (const Game::NodeId id : game.mainLine())
        nags.push_back(game.node(id).annotation.nags);
    QCOMPARE(nags, (std::vector<std::vector<int>>{{}, {1}, {2}, {3}, {4}, {5}, {6}, {1, 14, 255}}));
}

void TestPgn::headerEscapes()
{
    const Game game = onlyGame("[Event \"Der \\\"große\\\" Preis\"]\n[Site \"C:\\\\Schach\"]\n"
                               "[White \"Anna \"Turm\" Muster\"]\n[Black \"\"]\n  [ Round  \"1\" ] \n\n*");
    QCOMPARE(game.header("Event"), std::string_view("Der \"große\" Preis"));
    QCOMPARE(game.header("Site"), std::string_view("C:\\Schach"));
    QCOMPARE(game.header("White"), std::string_view("Anna \"Turm\" Muster"));
    QCOMPARE(game.header("Black"), std::string_view());
    QCOMPARE(game.header("Round"), std::string_view("1"));
    QCOMPARE(differenceBetween(game, onlyGame(writePgn(game))), QString());
}

void TestPgn::startPosition()
{
    const Game game = onlyGame("[SetUp \"1\"]\n[FEN \"4k3/4p3/8/8/8/8/4P3/4K3 b - - 3 30\"]\n\n30... e5 31. e4 *");
    QCOMPARE(mainLineOf(game), std::string("e7e5 e2e4"));
    QVERIFY(game.headers().empty());
    QCOMPARE(writePgn(game),
             std::string("[Result \"*\"]\n[SetUp \"1\"]\n[FEN \"4k3/4p3/8/8/8/8/4P3/4K3 b - - 3 30\"]\n\n"
                         "30... e5 31. e4 *\n\n"));
}

void TestPgn::severalGames()
{
    const PgnContent content = readPgn(std::string("\xEF\xBB\xBF") + kOperaGame + kChessCom + kLichess
                                       + "1. d4 d5 1/2-1/2 1. c4 *");
    QVERIFY(content.issues.empty());
    QCOMPARE(content.games.size(), std::size_t(5));
    QCOMPARE(content.games[1].header("White"), std::string_view("Muster-Anna"));
    QCOMPARE(mainLineOf(content.games[3]), std::string("d2d4 d7d5"));
    QCOMPARE(mainLineOf(content.games[4]), std::string("c2c4"));

    const PgnContent again = readPgn(writePgn(content.games));
    QVERIFY(again.issues.empty());
    QCOMPARE(again.games.size(), content.games.size());
    for (std::size_t i = 0; i < content.games.size(); ++i)
        QCOMPARE(differenceBetween(content.games[i], again.games[i]), QString());
}

void TestPgn::gamesWithoutMoves()
{
    QVERIFY(readPgn("").games.empty());
    QVERIFY(readPgn(" \r\n\t").issues.empty());
    QVERIFY(readPgn("* 1-0").games.empty());

    const PgnContent content = readPgn("[Event \"a\"]\n[Result \"1-0\"]\n\n1-0\n\n[Event \"b\"]\n\n[Event \"c\"]\n\n*\n");
    QCOMPARE(content.games.size(), std::size_t(3));
    QCOMPARE(content.games[1].header("Event"), std::string_view("b"));
    QVERIFY(content.games[0].result() == Result::WhiteWins);
}

void TestPgn::tolerantDetails()
{
    // Windows line endings, missing spaces, 0-0, en passant with a suffix
    QCOMPARE(mainLineOf(onlyGame("1.e4 e5\r\n2.Nf3 Nc6 3.Bc4 Bc5 4.0-0 Nf6*")),
             std::string("e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1 g8f6"));
    QCOMPARE(mainLineOf(onlyGame("1 e4 a6 2 e5 d5 3 exd6 e.p. *")), std::string("e2e4 a7a6 e4e5 d7d5 e5d6"));
    QCOMPARE(mainLineOf(onlyGame("1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. 0-0 Nf6 5. d3 0-0 *")),
             std::string("e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1 g8f6 d2d3 e8g8"));
    QCOMPARE(mainLineOf(onlyGame("1. e4 a6 2. e5 d5 3. exd6ep cxd6 *")), std::string("e2e4 a7a6 e4e5 d7d5 e5d6 c7d6"));
    QCOMPARE(mainLineOf(onlyGame("1. e4 a6 2. e5 d5 3. exd6 ep *")), std::string("e2e4 a7a6 e4e5 d7d5 e5d6"));
    for (const char *result : {"0-1", "1-0", "1/2-1/2"}) {
        const Game game = onlyGame("1. f3 e5 2. g4 Qh4#" + std::string(result));
        QCOMPARE(mainLineOf(game), std::string("f2f3 e7e5 g2g4 d8h4"));
        QCOMPARE(toText(game.result()), std::string_view(result));
    }
    // Only the first column starts an escaped line.
    const PgnContent percent = readPgn("1. e4 % e5 2. Nf3 *");
    QCOMPARE(mainLineOf(percent.games.at(0)), std::string("e2e4 e7e5 g1f3"));
    QCOMPARE(mainLineOf(onlyGame("1. e4 1\u2026 e5 2. Nf3 2...Nc6 *")), std::string("e2e4 e7e5 g1f3 b8c6"));
    for (const char *variant : {"standard", "Chess", "From Position", "", "?"})
        QCOMPARE(readPgn("[Variant \"" + std::string(variant) + "\"]\n\n1. e4 *").games.size(), std::size_t(1));
}

void TestPgn::writes()
{
    Game game;
    game.setHeader("ECO", "C50");
    game.setHeader("White", "Anna");
    game.setHeader("Event", "Test");
    game.setHeader("Result", "1-0"); // ignored, setResult applies
    const auto play = [&](const char *uci) { return *game.play(*readUci(game.node(game.mainLine().back()).position, uci)); };
    const Game::NodeId e4 = play("e2e4");
    const Game::NodeId e5 = play("e7e5");
    play("g1f3");
    game.annotation(Game::kStart).comment = "Los";
    game.annotation(e4).nags = {1, 14};
    game.annotation(e4).clock = 1h + 2min + 3s + 40ms;
    game.annotation(e5).comment = "eine } Klammer";
    game.explore(e4, *readUci(game.node(e4).position, "c7c5"));
    game.setResult(Result::Draw);
    QCOMPARE(writePgn(game),
             std::string("[Event \"Test\"]\n[White \"Anna\"]\n[Result \"1/2-1/2\"]\n[ECO \"C50\"]\n\n"
                         "{Los} 1. e4 $1 $14 {[%clk 1:02:03.04]} 1... e5 {eine ) Klammer} (1... c5) 2. Nf3 1/2-1/2\n\n"));
}

void TestPgn::writesExploredMoves()
{
    Game game;
    const Game::NodeId e4 = *game.play(*readUci(Position(), "e2e4"));
    const Game::NodeId e5 = *game.explore(e4, *readUci(game.node(e4).position, "e7e5"));
    game.explore(e5, *readUci(game.node(e5).position, "g1f3"));
    game.explore(e4, *readUci(game.node(e4).position, "c7c5"));
    const std::string text = writePgn(game);
    QCOMPARE(text, std::string("[Result \"*\"]\n\n1. e4 (1. e4 e5 (1... c5) 2. Nf3) *\n\n"));
    const Game again = onlyGame(text);
    QCOMPARE(again.mainLine().size(), std::size_t(2));
    QCOMPARE(differenceBetween(game, again), QString());
}

void TestPgn::savingNeverFinishesGame()
{
    // Nobody has played a move, the mate was only tried out.
    Game game;
    Game::NodeId node = Game::kStart;
    for (const char *uci : {"f2f3", "e7e5", "g2g4", "d8h4"})
        node = *game.explore(node, *readUci(game.node(node).position, uci));
    game.explore(Game::kStart, *readUci(Position(), "e2e4"));
    game.annotation(Game::kStart).comment = "Start";
    QVERIFY(!game.isFinished());
    const std::string text = writePgn(game);
    QCOMPARE(text, std::string("[Result \"*\"]\n\n{Start} (1. f3 (1. e4) 1... e5 2. g4 Qh4#) *\n\n"));
    const Game again = onlyGame(text);
    QVERIFY(!again.isFinished());
    QCOMPARE(differenceBetween(game, again), QString());
}

void TestPgn::writesDeepVariations()
{
    // Flat variations that share more and more moves become a deeply nested tree.
    const char *const dance[] = {"Nf3", "Nf6", "Ng1", "Ng8"};
    std::string prefix = "1. d4 d5 ";
    std::string pgn = "1. e4 ";
    for (int i = 0; i < 300; ++i) {
        pgn += '(' + prefix + (i % 2 == 0 ? "a3" : "a6") + ") ";
        prefix += std::string(dance[i % 4]) + ' ';
    }
    const Game game = onlyGame(pgn + '*');
    const Game again = onlyGame(writePgn(game));
    QCOMPARE(differenceBetween(game, again), QString());
}

void TestPgn::commentLikeHeader()
{
    Game game;
    game.play(*readUci(Position(), "e2e4"));
    game.annotation(1).comment = "one\n[Event \"x\"]\n[Event \"y\"]";
    const Game again = onlyGame(writePgn(game));
    QCOMPARE(again.node(1).annotation.comment, std::string("one [Event \"x\"] [Event \"y\"]"));
}

void TestPgn::roundTrip_data()
{
    QTest::addColumn<QByteArray>("pgn");
    QTest::newRow("Opera Game") << QByteArray(kOperaGame);
    QTest::newRow("Chess.com") << QByteArray(kChessCom);
    QTest::newRow("Lichess") << QByteArray(kLichess);
    QTest::newRow("deep variations") << QByteArray(
        "1. e4 e5 (1... c5 2. Nf3 (2. c3 d5 (2... Nf6 {ruhig} 3. e5 $1) 3. exd5) 2... d6 (2... e6)) 2. Nf3 Nc6 "
        "({or} 2... d6 {Philidor} 3. d4) (2... Nf6) 3. Bb5 (3. Bc4 Bc5 (3... Nf6)) (3. d4) 3... a6 *");
    QTest::newRow("same move in variations") << QByteArray(
        "1. e4 (1. d4 d5) ({noch mal} 1. d4 Nf6 (1... Nf6 {x} 2. c4) 2. Nf3) 1... e5 (1... e5 2. Nc3) (1... e5 2. d4) 2. Nf3 *");
    QTest::newRow("variations with a common start") << QByteArray(
        "1. e4 e5 (1... c5 2. Nf3 d6) (1... c5 2. Nf3 Nc6 3. d4) (1... c5 2. c3) 2. Nf3 *");
    QTest::newRow("variation anticipates the next move") << QByteArray(
        "1. e4 c5 (1... c5 2. c3 ({selten} 2. Nf3 d6)) 2. Nf3 {gespielt} Nc6 *");
    QTest::newRow("carriage return in a header") << QByteArray("[Event \"a\rb\"]\n\n1. e4 *");
    QTest::newRow("position") << QByteArray(
        "[FEN \"r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 10 20\"]\n\n20... O-O-O+ (20... O-O 21. O-O-O) 21. Kf2 Rdf8+ 1/2-1/2");
}

void TestPgn::roundTrip()
{
    QFETCH(QByteArray, pgn);
    const Game first = onlyGame(pgn.toStdString());
    const std::string text = writePgn(first);
    const Game second = onlyGame(text);
    QCOMPARE(differenceBetween(first, second), QString());
    QCOMPARE(writePgn(second), text);
}

QTEST_APPLESS_MAIN(TestPgn)
#include "tst_pgn.moc"
