// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/rules/live_game.h"
#include "tests/core/position_from_fen.h"

#include "core/notation/uci.h"
#include "core/rules/mating_material.h"

#include <QTest>

#include <algorithm>
#include <random>

using namespace room;
using namespace std::chrono_literals;
using core::Color;
using core::Result;

class TestLiveGame : public QObject
{
    Q_OBJECT

private slots:
    void clockStartsWithTheFirstMove();
    void refusesMoves();
    void endsOnTheBoard_data();
    void endsOnTheBoard();
    void moveAtZeroIsTooLate();
    void timeIsDrawnWithoutMatingMaterial();
    void resultsWithoutMatingMaterial();
    void drawOffers();
    void claims();
    void claimsAfterFiftyMoves();
    void abandoned();
    void aborted();
    void nothingHappensAfterTheEnd();
    void possibleEnds();
    void timeControls();
};

namespace {

// Moves separated by spaces, each after the same time
milliseconds play(LiveGame &game, const char *moves, milliseconds now = {}, milliseconds each = {})
{
    for (const QByteArray &uci : QByteArray(moves).split(' ')) {
        now += each;
        const Color color = lastPosition(game.game()).sideToMove();
        if (!game.play(color, movesPlayed(game.game()), uci.toStdString(), now))
            qFatal("Impossible move in test: %s", uci.constData());
    }
    return now;
}

} // namespace

void TestLiveGame::clockStartsWithTheFirstMove()
{
    LiveGame game(TimeControl{60s, 2s});
    QVERIFY(!game.deadline());
    game.checkTime(1h);
    QVERIFY(!game.end());

    QVERIFY(game.play(Color::White, 0, "e2e4", 1h));
    QCOMPARE(game.clock()->left(1h), (ClockTimes{60s, 60s})); // no increment for the free first move
    QCOMPARE(*game.deadline(), 1h + 60s);
    QVERIFY(game.play(Color::Black, 1, "e7e5", 1h + 10s));
    QCOMPARE(game.clock()->left(1h + 10s), (ClockTimes{60s, 52s}));
    QCOMPARE(game.clock()->left(1h + 15s), (ClockTimes{55s, 52s}));
    QCOMPARE(*game.game().node(game.game().mainLine().back()).annotation.clock, 52s);
}

void TestLiveGame::refusesMoves()
{
    LiveGame game(std::nullopt);
    QVERIFY(!game.play(Color::Black, 0, "e7e5", {})); // not their turn
    QVERIFY(!game.play(Color::White, 0, "e2e5", {})); // illegal
    QVERIFY(!game.play(Color::White, 0, "nonsense", {}));
    QVERIFY(!game.play(Color::White, 1, "e2e4", {})); // for another position
    QVERIFY(game.play(Color::White, 0, "e2e4", {}));
    QVERIFY(!game.play(Color::White, 0, "e2e4", {})); // twice
    QCOMPARE(movesPlayed(game.game()), 1);
}

void TestLiveGame::endsOnTheBoard_data()
{
    QTest::addColumn<QByteArray>("moves");
    QTest::addColumn<EndReason>("reason");
    QTest::addColumn<Result>("result");
    QTest::newRow("mate by black") << QByteArray("f2f3 e7e5 g2g4 d8h4") << EndReason::Checkmate << Result::BlackWins;
    QTest::newRow("mate by white") << QByteArray("e2e4 e7e5 d1h5 b8c6 f1c4 g8f6 h5f7") << EndReason::Checkmate
                                   << Result::WhiteWins;
    // Shortest known stalemate, by Sam Loyd
    QTest::newRow("stalemate") << QByteArray("e2e3 a7a5 d1h5 a8a6 h5a5 h7h5 h2h4 a6h6 a5c7 f7f6 c7d7 e8f7 d7b7 d8d3 "
                                             "b7b8 d3h7 b8c8 f7g6 c8e6")
                               << EndReason::Stalemate << Result::Draw;
    QTest::newRow("fivefold repetition")
        << QByteArray("g1f3 g8f6 f3g1 f6g8 ").repeated(4).trimmed() << EndReason::FivefoldRepetition << Result::Draw;
}

void TestLiveGame::endsOnTheBoard()
{
    QFETCH(QByteArray, moves);
    LiveGame game(TimeControl{60s});
    play(game, moves);
    QVERIFY(game.end().has_value());
    QTEST(game.end()->reason, "reason");
    QTEST(game.game().result(), "result");
    QVERIFY(game.game().isFinished());
    QVERIFY(!game.deadline());
}

void TestLiveGame::moveAtZeroIsTooLate()
{
    LiveGame late(TimeControl{60s});
    play(late, "e2e4");
    LiveGame justInTime = late;

    QVERIFY(justInTime.play(Color::Black, 1, "e7e5", 60s - 1ms));
    QVERIFY(!justInTime.end());
    QVERIFY(!late.play(Color::Black, 1, "e7e5", 60s));
    QCOMPARE(late.end(), (GameEnd{EndReason::Time, Color::Black}));
    QCOMPARE(late.game().result(), Result::WhiteWins);
    QCOMPARE(late.clock()->left(2min), (ClockTimes{60s, 0s}));
    QCOMPARE(movesPlayed(late.game()), 1);
}

void TestLiveGame::timeIsDrawnWithoutMatingMaterial()
{
    // White takes everything until Black has only the king.
    LiveGame game(TimeControl{3h});
    std::mt19937 random(1);
    milliseconds now{0};
    while (core::hasMatingMaterial(lastPosition(game.game()), Color::Black)) {
        const core::Position &position = lastPosition(game.game());
        std::optional<core::Move> chosen;
        // A capture by White if there is one, otherwise anything that keeps the game going. Black avoids captures.
        std::vector<core::Move> moves = position.legalMoves();
        std::rotate(moves.begin(), moves.begin() + static_cast<long>(random() % moves.size()), moves.end());
        for (const core::Move &move : moves) {
            const bool captures = position.pieceAt(move.to).has_value();
            const core::Position after = *position.after(move);
            if (after.ending() != core::Ending::None)
                continue;
            if (!chosen || captures == (position.sideToMove() == Color::White))
                chosen = move;
        }
        QVERIFY(chosen.has_value());
        now += 1ms;
        QVERIFY(game.play(position.sideToMove(), movesPlayed(game.game()), core::writeUci(*chosen), now));
        QVERIFY(!game.end());
    }
    if (lastPosition(game.game()).sideToMove() == Color::Black) {
        const core::Move move = lastPosition(game.game()).legalMoves().front();
        QVERIFY(game.play(Color::Black, movesPlayed(game.game()), core::writeUci(move), now));
        QVERIFY(!game.end());
    }
    game.checkTime(*game.deadline());
    QCOMPARE(game.end(), (GameEnd{EndReason::Time, Color::White}));
    QCOMPARE(game.game().result(), Result::Draw);
}

void TestLiveGame::resultsWithoutMatingMaterial()
{
    // White has a rook, Black only the king.
    const core::Position rook = positionFromFen("4k3/8/8/8/8/8/8/R3K3 w - - 0 1");
    for (const EndReason reason : {EndReason::Time, EndReason::Abandoned}) {
        QCOMPARE(resultOf({reason, Color::White}, rook), Result::Draw);
        QCOMPARE(resultOf({reason, Color::Black}, rook), Result::WhiteWins);
    }
    // Resigning is a decision, not a missing move.
    QCOMPARE(resultOf({EndReason::Resignation, Color::White}, rook), Result::BlackWins);

    const core::Game kings(positionFromFen("4k3/8/8/8/8/8/8/N3K3 w - - 0 1"));
    QCOMPARE(endOnBoard(kings), GameEnd{EndReason::InsufficientMaterial});
    QCOMPARE(resultOf({EndReason::InsufficientMaterial}, lastPosition(kings)), Result::Draw);
}

void TestLiveGame::drawOffers()
{
    LiveGame game(std::nullopt);
    play(game, "e2e4");
    game.agreeToDraw(Color::White, {});
    QCOMPARE(game.drawOffer(), Color::White);
    game.agreeToDraw(Color::White, {}); // The own offer again is no agreement.
    game.declineDraw(Color::White, {});
    QCOMPARE(game.drawOffer(), Color::White);
    game.declineDraw(Color::Black, {});
    QVERIFY(!game.drawOffer());

    // The next move of the opponent is an answer, the own one is not.
    game.agreeToDraw(Color::Black, {});
    play(game, "e7e5");
    QCOMPARE(game.drawOffer(), Color::Black);
    play(game, "g1f3");
    QVERIFY(!game.drawOffer());
    QVERIFY(!game.end());

    game.agreeToDraw(Color::Black, {});
    game.agreeToDraw(Color::White, {});
    QCOMPARE(game.end(), GameEnd{EndReason::DrawAgreement});
    QCOMPARE(game.game().result(), Result::Draw);
    QVERIFY(!game.drawOffer());
}

void TestLiveGame::claims()
{
    LiveGame game(std::nullopt);
    play(game, "g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1");
    game.claimDraw(Color::Black, {});
    QVERIFY(!game.end());
    play(game, "f6g8");
    game.claimDraw(Color::Black, {}); // Only the player to move may claim.
    QVERIFY(!game.end());
    game.claimDraw(Color::White, {});
    QCOMPARE(game.end(), GameEnd{EndReason::ThreefoldRepetition});
    QCOMPARE(game.game().result(), Result::Draw);
}

void TestLiveGame::claimsAfterFiftyMoves()
{
    // Both rooks walk around without repeating a position three times, first until a draw may be claimed and then
    // until the game ends by itself.
    LiveGame game(std::nullopt);
    play(game, "a2a4 a7a5 h2h4 h7h5");
    std::mt19937 random(7);
    std::optional<LiveGame> claimed;
    while (!game.end()) {
        const core::Position &position = lastPosition(game.game());
        std::vector<core::Move> quiet;
        for (const core::Move &move : position.legalMoves()) {
            if (position.pieceAt(move.from)->type != core::PieceType::Pawn && !position.pieceAt(move.to))
                quiet.push_back(move);
        }
        QVERIFY(!quiet.empty());
        play(game, core::writeUci(quiet[random() % quiet.size()]).c_str());
        const std::optional<GameEnd> claimable = claimableDraw(game.game());
        QCOMPARE(claimable == GameEnd{EndReason::FiftyMoves},
                 lastPosition(game.game()).halfmoveClock() >= 100 && !game.end()
                     && !game.game().drawClaimsAt(game.game().mainLine().back()).threefoldRepetition);
        if (claimable == GameEnd{EndReason::FiftyMoves} && !claimed)
            claimed = game;
    }
    QVERIFY(claimed.has_value());
    claimed->claimDraw(lastPosition(claimed->game()).sideToMove(), {});
    QCOMPARE(claimed->end(), GameEnd{EndReason::FiftyMoves});
    QCOMPARE(game.end(), GameEnd{EndReason::SeventyFiveMoves});
    QCOMPARE(game.game().result(), Result::Draw);
}

void TestLiveGame::abandoned()
{
    LiveGame one(std::nullopt);
    LiveGame both(std::nullopt);
    play(one, "e2e4 e7e5");
    play(both, "e2e4 e7e5");
    one.abandon(Color::White, {});
    both.abandon(std::nullopt, {});
    QCOMPARE(one.game().result(), Result::BlackWins);
    QCOMPARE(both.game().result(), Result::Open);
    QVERIFY(one.end() && both.end());
}

void TestLiveGame::aborted()
{
    for (const char *moves : {"", "e2e4", "e2e4 e7e5"}) {
        for (const bool resigns : {true, false}) {
            LiveGame game(TimeControl{60s});
            if (*moves)
                play(game, moves);
            if (resigns)
                game.resign(Color::White, 1s);
            else
                game.abandon(Color::White, 1s);
            const bool counts = movesPlayed(game.game()) == 2;
            QCOMPARE(game.end()->reason == EndReason::Aborted, !counts);
            QCOMPARE(game.end()->loser.has_value(), counts);
            QCOMPARE(game.game().result(), counts ? Result::BlackWins : Result::Open);
            QVERIFY(isPossibleEnd(game.end(), game.game(), true));
        }
    }
}

void TestLiveGame::nothingHappensAfterTheEnd()
{
    LiveGame game(TimeControl{60s});
    play(game, "e2e4 e7e5 g1f3");
    game.resign(Color::White, 5s);
    const GameEnd end{EndReason::Resignation, Color::White};
    QCOMPARE(game.end(), end);
    QCOMPARE(game.game().result(), Result::BlackWins);
    QVERIFY(!game.play(Color::Black, 3, "b8c6", 6s));
    game.resign(Color::Black, 7s);
    game.agreeToDraw(Color::Black, 7s);
    game.agreeToDraw(Color::White, 7s);
    game.claimDraw(Color::Black, 7s);
    game.abandon(Color::Black, 7s);
    game.checkTime(5min);
    QCOMPARE(game.end(), end);
    QVERIFY(!game.drawOffer());
    QCOMPARE(game.clock()->left(5min), (ClockTimes{60s, 55s}));

    // Resigning after the time is up does not change why the game has ended.
    LiveGame late(TimeControl{60s});
    play(late, "e2e4");
    late.resign(Color::White, 2min);
    QCOMPARE(late.end(), (GameEnd{EndReason::Time, Color::Black}));
}

void TestLiveGame::possibleEnds()
{
    LiveGame mate(std::nullopt);
    play(mate, "f2f3 e7e5 g2g4 d8h4");
    QVERIFY(isPossibleEnd(mate.end(), mate.game(), false));
    QVERIFY(!isPossibleEnd(std::nullopt, mate.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Checkmate, Color::Black}, mate.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Resignation, Color::Black}, mate.game(), false));

    LiveGame open(std::nullopt);
    play(open, "e2e4");
    QVERIFY(isPossibleEnd(std::nullopt, open.game(), false));
    for (const EndReason reason :
         {EndReason::Checkmate, EndReason::Stalemate, EndReason::InsufficientMaterial, EndReason::SeventyFiveMoves,
          EndReason::FivefoldRepetition, EndReason::FiftyMoves, EndReason::ThreefoldRepetition}) {
        QVERIFY(!isPossibleEnd(GameEnd{reason}, open.game(), true));
        QVERIFY(!isPossibleEnd(GameEnd{reason, Color::Black}, open.game(), true));
    }
    QVERIFY(isPossibleEnd(GameEnd{EndReason::Aborted}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Aborted, Color::White}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Resignation, Color::White}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Abandoned, Color::White}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Resignation}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::DrawAgreement, Color::White}, open.game(), false));
    QVERIFY(isPossibleEnd(GameEnd{EndReason::Time, Color::Black}, open.game(), true));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Time, Color::Black}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Time, Color::White}, open.game(), true)); // Their clock stands still.
    play(open, "e7e5");
    QVERIFY(isPossibleEnd(GameEnd{EndReason::Abandoned}, open.game(), false));
    QVERIFY(isPossibleEnd(GameEnd{EndReason::Resignation, Color::White}, open.game(), false));
    QVERIFY(!isPossibleEnd(GameEnd{EndReason::Aborted}, open.game(), false));
}

void TestLiveGame::timeControls()
{
    QVERIFY(isValid({1s, 0s}));
    QVERIFY(isValid({3h, 3min}));
    QVERIFY(!isValid({0s, 1s}));
    QVERIFY(!isValid({3h + 1ms, 0s}));
    QVERIFY(!isValid({60s, -1s}));
    QVERIFY(!isValid({60s, 4min}));
}

QTEST_APPLESS_MAIN(TestLiveGame)
#include "tst_live_game.moc"
