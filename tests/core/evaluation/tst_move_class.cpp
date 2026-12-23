// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"
#include "known_moves.h"

#include "core/evaluation/game_review.h"
#include "core/evaluation/move_class.h"
#include "core/notation/pgn_reader.h"
#include "core/notation/uci.h"

#include <QTest>

#include <cmath>

using namespace core;

namespace {

constexpr double kSlope = 0.00368208;

// Centipawns with these expected points for White, without a rating
int centipawnsFor(double points)
{
    return static_cast<int>(std::lround(std::log(points / (1 - points)) / kSlope));
}

Score cp(int value) { return Centipawns{value}; }
Score mate(int moves, Color winner = Color::White) { return Mate{moves, winner}; }

Move moveIn(const Position &position, std::string_view text)
{
    const std::optional<Move> move = readUci(position, text);
    if (!move)
        qFatal("Illegal move in test: %s", std::string(text).c_str());
    return *move;
}

// played: the move, best: the choice of the engine
PlayedMove playedMove(std::string_view fen, std::string_view played, std::string_view best, const Score &before,
                      const Score &after, const std::optional<Score> &alternative = std::nullopt)
{
    const Position position = positionFromFen(fen);
    return {position, moveIn(position, played), {before, {moveIn(position, best)}, alternative}, {after, {}, {}}};
}

constexpr std::string_view kStart = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
constexpr std::string_view kBlackToMove = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1";

} // namespace

Q_DECLARE_METATYPE(PlayedMove)

class TestMoveClass : public QObject
{
    Q_OBJECT

private slots:
    void respectsThresholds_data();
    void respectsThresholds();
    void dependsOnRating();
    void handlesMates_data();
    void handlesMates();
    void recognizesTheory();
    void recognizesBrilliantMoves_data();
    void recognizesBrilliantMoves();
    void judgesKnownMoves_data();
    void judgesKnownMoves();
    void recognizesGreatMoves_data();
    void recognizesGreatMoves();
    void recognizesMissedChances_data();
    void recognizesMissedChances();
    void reviewsOnlyFinishedGames();
    void waitsForNeededPositions();
    void knowsEndOfGame();
};

void TestMoveClass::respectsThresholds_data()
{
    QTest::addColumn<double>("loss");
    QTest::addColumn<MoveClass>("expected");
    QTest::newRow("no loss, but not the best move") << 0.0 << MoveClass::Excellent;
    QTest::newRow("gain by a deeper search") << -0.05 << MoveClass::Excellent;
    QTest::newRow("up to 0.02") << 0.0195 << MoveClass::Excellent;
    QTest::newRow("above 0.02") << 0.0205 << MoveClass::Good;
    QTest::newRow("up to 0.05") << 0.0495 << MoveClass::Good;
    QTest::newRow("above 0.05") << 0.0505 << MoveClass::Inaccuracy;
    QTest::newRow("up to 0.10") << 0.0995 << MoveClass::Inaccuracy;
    QTest::newRow("above 0.10") << 0.1005 << MoveClass::Mistake;
    QTest::newRow("up to 0.20") << 0.1995 << MoveClass::Mistake;
    QTest::newRow("above 0.20") << 0.2005 << MoveClass::Blunder;
}

// Centipawns are integers, so the losses are only exact to about 0.0005.
void TestMoveClass::respectsThresholds()
{
    QFETCH(double, loss);
    QFETCH(MoveClass, expected);
    const PlayedMove white = playedMove(kStart, "a2a3", "e2e4", cp(0), cp(centipawnsFor(0.5 - loss)));
    QCOMPARE(classify(white), expected);
    QVERIFY(std::abs(expectedPointsLost(white) - std::max(0.0, loss)) < 0.0005);
    const PlayedMove black = playedMove(kBlackToMove, "a7a6", "e7e5", cp(0), cp(centipawnsFor(0.5 + loss)));
    QCOMPARE(classify(black), expected);
    // The engine's own choice stays the best move, even if the next search disagrees.
    const PlayedMove best = playedMove(kStart, "e2e4", "e2e4", cp(0), cp(centipawnsFor(0.5 - loss)));
    QCOMPARE(classify(best), MoveClass::Best);
    QCOMPARE(expectedPointsLost(best), 0.0);
}

void TestMoveClass::dependsOnRating()
{
    PlayedMove played = playedMove(kStart, "a2a3", "e2e4", cp(0), cp(-115));
    played.rating = 2500;
    QCOMPARE(classify(played), MoveClass::Mistake);
    played.rating = 1000;
    QCOMPARE(classify(played), MoveClass::Inaccuracy);
}

void TestMoveClass::handlesMates_data()
{
    QTest::addColumn<Score>("before");
    QTest::addColumn<Score>("after");
    QTest::addColumn<bool>("engineMove");
    QTest::addColumn<MoveClass>("expected");

    QTest::newRow("mate found") << mate(3) << mate(2) << true << MoveClass::Best;
    QTest::newRow("another mate just as fast") << mate(3) << mate(2) << false << MoveClass::Best;
    QTest::newRow("slower mate") << mate(3) << mate(5) << false << MoveClass::Excellent;
    QTest::newRow("mates") << mate(1) << mate(0) << false << MoveClass::Best;
    QTest::newRow("mates unexpectedly") << cp(500) << mate(0) << false << MoveClass::Best;
    QTest::newRow("mate missed, still winning") << mate(3) << cp(900) << false << MoveClass::Good;
    QTest::newRow("mate missed, advantage left") << mate(3) << cp(400) << false << MoveClass::Mistake;
    QTest::newRow("mate missed, equal") << mate(3) << cp(0) << false << MoveClass::Blunder;
    QTest::newRow("from mate to getting mated") << mate(1) << mate(2, Color::Black) << false << MoveClass::Blunder;
    QTest::newRow("allows mate") << cp(0) << mate(1, Color::Black) << false << MoveClass::Blunder;
    QTest::newRow("allows mate in a lost position") << cp(-900) << mate(4, Color::Black) << false << MoveClass::Good;
    QTest::newRow("gets mated anyway") << mate(5, Color::Black) << mate(1, Color::Black) << false << MoveClass::Excellent;
    QTest::newRow("only defense against mate") << mate(5, Color::Black) << mate(5, Color::Black) << true << MoveClass::Best;
    QTest::newRow("opponent overlooked an escape") << mate(5, Color::Black) << cp(0) << false << MoveClass::Excellent;
}

void TestMoveClass::handlesMates()
{
    QFETCH(Score, before);
    QFETCH(Score, after);
    QFETCH(bool, engineMove);
    QFETCH(MoveClass, expected);
    QCOMPARE(classify(playedMove(kStart, "a2a3", engineMove ? "a2a3" : "e2e4", before, after)), expected);

    const auto mirrored = [](Score score) {
        if (Mate *mate = std::get_if<Mate>(&score))
            mate->winner = mate->winner == Color::White ? Color::Black : Color::White;
        else
            std::get<Centipawns>(score).value *= -1;
        return score;
    };
    QCOMPARE(classify(playedMove(kBlackToMove, "a7a6", engineMove ? "a7a6" : "e7e5", mirrored(before), mirrored(after))),
             expected);
}

void TestMoveClass::recognizesTheory()
{
    PlayedMove played = playedMove(kStart, "f2f3", "e2e4", cp(30), cp(-60));
    played.theory = true;
    QCOMPARE(classify(played), MoveClass::Theory);
    played = playedMove("rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq g3 0 2", "d8h4", "d8h4",
                        mate(1, Color::Black), mate(0, Color::Black));
    played.theory = true;
    QCOMPARE(classify(played), MoveClass::Best);
    played = playedMove(kStart, "f2f3", "e2e4", cp(30), mate(1, Color::Black));
    played.theory = true;
    QCOMPARE(classify(played), MoveClass::Blunder);
}

void TestMoveClass::recognizesBrilliantMoves_data()
{
    QTest::addColumn<PlayedMove>("played");
    QTest::addColumn<MoveClass>("expected");

    // Opera Game, 10. Nxb5: a knight for two pawns
    constexpr std::string_view knight = "rn2kb1r/p3qppp/2p2n2/1p2p1B1/2B1P3/1QN5/PPP2PPP/R3K2R w KQkq - 0 10";
    QTest::newRow("sacrifice") << playedMove(knight, "c3b5", "c3b5", cp(350), cp(340), cp(280)) << MoveClass::Brilliant;
    QTest::newRow("almost the best move") << playedMove(knight, "c3b5", "c4e2", cp(350), cp(335)) << MoveClass::Brilliant;
    QTest::newRow("too much is lost") << playedMove(knight, "c3b5", "c4e2", cp(350), cp(300)) << MoveClass::Good;
    QTest::newRow("bad position afterwards") << playedMove(knight, "c3b5", "c3b5", cp(-150), cp(-150), cp(-160)) << MoveClass::Best;
    QTest::newRow("still equal afterwards") << playedMove(knight, "c3b5", "c3b5", cp(-20), cp(-20), cp(-30)) << MoveClass::Brilliant;
    QTest::newRow("completely winning anyway") << playedMove(knight, "c3b5", "c3b5", cp(900), cp(900), cp(620)) << MoveClass::Best;
    QTest::newRow("mate anyway") << playedMove(knight, "c3b5", "c3b5", mate(3), mate(2), mate(4)) << MoveClass::Best;
    QTest::newRow("no sacrifice") << playedMove(knight, "c4e2", "c4e2", cp(350), cp(340), cp(300)) << MoveClass::Best;

    // The queen sacrifice at the end. Only the king could also take, but the move forces mate.
    constexpr std::string_view queen = "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 0 16";
    QTest::newRow("sacrifice that mates") << playedMove(queen, "b3b8", "b3b8", mate(2), mate(1), cp(300)) << MoveClass::Brilliant;

    PlayedMove sham = playedMove("rn1qkbnr/ppp2ppp/8/8/2B1P1b1/3P1N2/PPP2PPP/RNBQK2R w KQkq - 0 5", "c4f7", "c4f7", cp(200), cp(200), cp(180));
    QTest::newRow("sacrifice without a known line") << sham << MoveClass::Brilliant;
    Position current = *sham.position.after(sham.move);
    for (const std::string_view text : {"e8f7", "f3e5", "f7e8", "e5g4"}) {
        sham.after.line.push_back(moveIn(current, text));
        current = *current.after(sham.after.line.back());
    }
    QTest::newRow("material comes back at once") << sham << MoveClass::Best;
    sham.after.score = mate(5);
    QTest::newRow("material comes back, but it is mate") << sham << MoveClass::Brilliant;
    QTest::newRow("only legal move")
        << playedMove("6k1/5ppp/8/8/8/3Q4/5PPP/4r1K1 w - - 0 1", "d3f1", "d3f1", cp(0), cp(0), cp(-900)) << MoveClass::Best;

    // For weak players, 0.90 is only reached at eleven pawns.
    PlayedMove weak = playedMove(knight, "c3b5", "c3b5", cp(1100), cp(1100), cp(650));
    weak.rating = 1000;
    QTest::newRow("completely winning anyway, low rating") << weak << MoveClass::Best;
}

void TestMoveClass::recognizesBrilliantMoves()
{
    QFETCH(PlayedMove, played);
    QFETCH(MoveClass, expected);
    QCOMPARE(classify(played), expected);
}

void TestMoveClass::judgesKnownMoves_data()
{
    QTest::addColumn<int>("index");
    for (int i = 0; i < static_cast<int>(std::size(kKnownMoves)); ++i)
        QTest::newRow(kKnownMoves[i].name) << i;
}

void TestMoveClass::judgesKnownMoves()
{
    QFETCH(int, index);
    const KnownMove &known = kKnownMoves[index];
    PlayedMove played = playedMove(known.fen, known.move, known.best, known.before, known.after, known.alternative);
    Position current = *played.position.after(played.move);
    for (const QByteArray &text : QByteArray(known.line).split(' ')) {
        played.after.line.push_back(moveIn(current, text.toStdString()));
        current = *current.after(played.after.line.back());
    }
    QCOMPARE(classify(played) == MoveClass::Brilliant, known.brilliant);
}

void TestMoveClass::recognizesGreatMoves_data()
{
    QTest::addColumn<PlayedMove>("played");
    QTest::addColumn<MoveClass>("expected");

    QTest::newRow("only move that keeps the balance") << playedMove(kStart, "e2e4", "e2e4", cp(0), cp(0), cp(-150)) << MoveClass::Great;
    QTest::newRow("only move that wins") << playedMove(kStart, "e2e4", "e2e4", cp(300), cp(300), cp(20)) << MoveClass::Great;
    QTest::newRow("not the best move") << playedMove(kStart, "d2d4", "e2e4", cp(0), cp(0), cp(-150)) << MoveClass::Excellent;
    QTest::newRow("gap too small") << playedMove(kStart, "e2e4", "e2e4", cp(0), cp(0), cp(-100)) << MoveClass::Best;
    QTest::newRow("gap unknown") << playedMove(kStart, "e2e4", "e2e4", cp(0), cp(0)) << MoveClass::Best;
    QTest::newRow("still lost") << playedMove(kStart, "e2e4", "e2e4", cp(-200), cp(-200), cp(-900)) << MoveClass::Best;
    QTest::newRow("completely winning anyway") << playedMove(kStart, "e2e4", "e2e4", mate(3), mate(2), cp(600)) << MoveClass::Best;

    QTest::newRow("completely winning against Black")
        << playedMove(kBlackToMove, "e7e5", "e7e5", mate(3, Color::Black), mate(2, Color::Black), cp(-600)) << MoveClass::Best;
    PlayedMove weak = playedMove(kStart, "e2e4", "e2e4", mate(3), mate(2), cp(1000));
    weak.rating = 1000;
    QTest::newRow("mate is not needed to win, low rating") << weak << MoveClass::Best;
    weak.before.alternative = cp(500);
    QTest::newRow("mate decides, low rating") << weak << MoveClass::Great;
    // The only good move, but a mate in one needs no special insight.
    QTest::newRow("mates")
        << playedMove("6k1/5ppp/8/8/8/2r5/r4PPP/3R2K1 w - - 0 1", "d1d8", "d1d8", mate(1), mate(0), cp(-300)) << MoveClass::Best;
    // The king can only take the rook.
    QTest::newRow("only legal move")
        << playedMove("k7/8/8/8/8/8/1r6/K7 w - - 0 1", "a1b2", "a1b2", cp(0), cp(0), cp(-900)) << MoveClass::Best;

    // Takes what hangs
    constexpr std::string_view hanging = "3qk3/8/8/3r4/8/8/3Q4/3RK3 w - - 0 1";
    QTest::newRow("wins material by a simple capture") << playedMove(hanging, "d2d5", "d2d5", cp(500), cp(500), cp(0)) << MoveClass::Best;

    // White has just taken a knight on c6, and Black takes back.
    PlayedMove back = playedMove("r1bqkbnr/ppp2ppp/2B5/4p3/4P3/8/PPPP1PPP/RNBQK2R b KQkq - 0 5", "b7c6", "b7c6", cp(30), cp(30), cp(400));
    back.previous = PlayedMove::Previous{positionFromFen("r1bqkbnr/ppp2ppp/2n5/1B2p3/4P3/8/PPPP1PPP/RNBQK2R w KQkq - 0 5"),
                                         {Square::at(1, 4), Square::at(2, 5)}, cp(30)};
    QTest::newRow("takes back") << back << MoveClass::Best;
}

void TestMoveClass::recognizesGreatMoves()
{
    QFETCH(PlayedMove, played);
    QFETCH(MoveClass, expected);
    QCOMPARE(classify(played), expected);
}

void TestMoveClass::recognizesMissedChances_data()
{
    QTest::addColumn<Score>("original"); // before the mistake of the opponent
    QTest::addColumn<Score>("before");
    QTest::addColumn<Score>("after");
    QTest::addColumn<MoveClass>("expected");
    QTest::newRow("gives the chance back") << cp(0) << cp(-500) << cp(0) << MoveClass::Miss;
    QTest::newRow("slightly worse than originally") << cp(0) << cp(-500) << cp(90) << MoveClass::Miss;
    QTest::newRow("mate missed") << cp(0) << mate(2, Color::Black) << cp(-50) << MoveClass::Miss;
    QTest::newRow("own blunder on top") << cp(0) << cp(-500) << cp(300) << MoveClass::Blunder;
    QTest::newRow("still winning") << cp(0) << cp(-900) << cp(-400) << MoveClass::Mistake;
    QTest::newRow("was never winning") << cp(0) << cp(-200) << cp(0) << MoveClass::Mistake;
    QTest::newRow("opponent did nothing wrong") << cp(-450) << cp(-500) << cp(0) << MoveClass::Blunder;
    QTest::newRow("almost nothing lost") << cp(0) << cp(-260) << cp(-150) << MoveClass::Inaccuracy;
}

void TestMoveClass::recognizesMissedChances()
{
    QFETCH(Score, original);
    QFETCH(Score, before);
    QFETCH(Score, after);
    QFETCH(MoveClass, expected);
    PlayedMove played = playedMove(kBlackToMove, "a7a6", "e7e5", before, after);
    played.previous = PlayedMove::Previous{positionFromFen(kStart), {Square::at(4, 1), Square::at(4, 3)}, original};
    QCOMPARE(classify(played), expected);
    played.previous.reset();
    QVERIFY(classify(played) != MoveClass::Miss);
}

void TestMoveClass::reviewsOnlyFinishedGames()
{
    const std::vector<std::optional<Evaluation>> evaluations(3, Evaluation{cp(0), {}, {}});
    const Game finished = readPgn("1. e4 e5 1-0").games.front();
    QVERIFY(reviewMove(finished, 1, evaluations));
    QVERIFY(reviewAccuracy(finished, evaluations).white);

    const Game open = readPgn("1. e4 e5 *").games.front();
    QVERIFY(!reviewMove(open, 1, evaluations));
    QVERIFY(!reviewAccuracy(open, evaluations).white);
    QVERIFY(!reviewAccuracy(open, evaluations).black);
}

void TestMoveClass::waitsForNeededPositions()
{
    const Game game = readPgn("[WhiteElo \"?\"]\n[BlackElo \"1000\"]\n\n1. h4 h5 2. a4 a5 1-0").games.front();
    std::vector<std::optional<Evaluation>> evaluations(5);
    evaluations[2] = Evaluation{cp(0), {}, {}};
    evaluations[3] = Evaluation{cp(-115), {}, {}};
    QVERIFY(!reviewMove(game, 3, evaluations)); // Whether it is a miss depends on the position before move 2.
    evaluations[1] = Evaluation{cp(0), {}, {}};
    QCOMPARE(reviewMove(game, 3, evaluations)->moveClass, MoveClass::Mistake);
    evaluations[4] = Evaluation{cp(0), {}, {}};
    QCOMPARE(reviewMove(game, 4, evaluations)->moveClass, MoveClass::Inaccuracy); // rating of Black
    QVERIFY(!reviewAccuracy(game, evaluations).white);
    QVERIFY(!reviewMove(game, 0, evaluations));
    QVERIFY(!reviewMove(game, 5, evaluations));
}

void TestMoveClass::knowsEndOfGame()
{
    const auto endOf = [](std::string_view fen) { return evaluationAtEnd(Game(positionFromFen(fen)), Game::kStart); };
    QVERIFY(!endOf(kStart));
    QCOMPARE(endOf("3R2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 1 1")->score, mate(0));
    QCOMPARE(endOf("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1")->score, cp(0));
    QCOMPARE(endOf("4k3/8/8/8/8/8/8/4K3 w - - 0 1")->score, cp(0));
}

QTEST_GUILESS_MAIN(TestMoveClass)
#include "tst_move_class.moc"
