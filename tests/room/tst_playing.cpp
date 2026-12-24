// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/core/same_game.h"
#include "tests/room/room_setup.h"

#include "core/notation/pgn_reader.h"
#include "core/notation/pgn_writer.h"
#include "room/protocol/timing.h"

using namespace room;
using namespace std::chrono_literals;
using core::Color;
using core::Result;

// Whole games between two apps, without failures.
class TestPlaying : public QObject
{
    Q_OBJECT

private slots:
    void twoGames();
    void showsOwnMovesAtOnce();
    void takesBackRefusedMove();
    void clocksRunOnBothSides();
    void timeRunsOut();
    void moveAndTimeAtTheSameMoment_data();
    void moveAndTimeAtTheSameMoment();
    void moveMeetsResignation();
    void drawOffers();
    void crossedDrawOffers();
    void claimsDraw();
    void endsOnTheBoard();
    void rematchNeedsBoth();
    void leavingLosesTheGame();
    void nobodyLosesBeforeBothHaveMoved_data();
    void nobodyLosesBeforeBothHaveMoved();
    void ignoresActionsWithoutGame();
};

void TestPlaying::twoGames()
{
    TestRoom room(TimeControl{3min, 2s});
    room.white.delay = room.black.delay = 40ms;
    room.begin();
    for (const Player *player : {&room.white, &room.black}) {
        QVERIFY(player->participant->isPlaying());
        QVERIFY(!player->game().isFinished());
    }
    QCOMPARE(room.white.color(), Color::White);
    QCOMPARE(room.black.color(), Color::Black);

    // Paul Morphy against the Duke of Brunswick and Count Isouard, Paris 1858
    room.play({"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "c8g4", "d4e5", "g4f3", "d1f3", "d6e5", "f1c4",
               "g8f6", "f3b3", "d8e7", "b1c3", "c7c6", "c1g5", "b7b5", "c3b5", "c6b5", "c4b5", "b8d7",
               "e1c1", "a8d8", "d1d7", "d8d7", "h1d1", "e7e6", "b5d7", "f6d7", "b3b8", "d7b8", "d1d8"},
              3s);
    for (const Player *player : {&room.white, &room.black}) {
        QVERIFY(!player->participant->isPlaying());
        QCOMPARE(player->end(), (GameEnd{EndReason::Checkmate, Color::Black}));
        QCOMPARE(player->game().result(), Result::WhiteWins);
        QVERIFY(player->game().isFinished());
        QCOMPARE(player->game().header("White"), std::string_view("Anna"));
        QCOMPARE(player->game().header("Black"), std::string_view("Ben"));
        QCOMPARE(player->game().header("TimeControl"), std::string_view("180+2"));
        QCOMPARE(movesPlayed(player->game()), 33);
    }
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
    const core::Game first = room.white.game();
    // Every move has its time, and the game survives being stored.
    for (std::size_t i = 1; i < first.mainLine().size(); ++i)
        QVERIFY(first.node(first.mainLine()[i]).annotation.clock.has_value());
    const auto stored = core::readPgn(core::writePgn(first));
    QCOMPARE(stored.games.size(), std::size_t(1));
    QCOMPARE(differenceBetween(stored.games.front(), first), QString());

    room.white.participant->agreeToRematch();
    room.black.participant->agreeToRematch();
    room.settle();
    QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
    QCOMPARE(room.white.color(), Color::Black);
    QCOMPARE(room.black.color(), Color::White);
    QCOMPARE(room.black.game().header("White"), std::string_view("Ben"));
    QCOMPARE(room.white.clock(Color::White), 3min);
    room.play({"f2f3", "e7e5", "g2g4", "d8h4"}, 1s);
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Checkmate, Color::White}));
    QCOMPARE(room.black.end(), room.white.end());
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
    QVERIFY(!room.white.participant->isPlaying() && !room.black.participant->isPlaying());
}

void TestPlaying::showsOwnMovesAtOnce()
{
    TestRoom room(TimeControl{60s});
    room.white.delay = room.black.delay = 100ms;
    room.begin();
    QVERIFY(!room.black.move("e2e4")); // not their turn
    QVERIFY(room.white.move("e2e4"));
    QCOMPARE(movesPlayed(room.white.game()), 1);
    QCOMPARE(movesPlayed(room.black.game()), 0);
    QVERIFY(!room.white.participant->move({core::Square::at(3, 1), core::Square::at(3, 3)})); // not twice
    room.settle();
    QCOMPARE(movesPlayed(room.black.game()), 1);
    QVERIFY(!room.white.participant->game()->unconfirmedMove());
}

void TestPlaying::takesBackRefusedMove()
{
    // An honest app never sends such a move, so the host here is a simple one that refuses everything.
    SimulatedTime time;
    const auto line = std::make_shared<MemoryLine>(time);
    const std::unique_ptr<Connection> host = line->createEnd(1);
    Participant participant([&] { return line->createEnd(0); }, Access{createSecret()}, [] { return AppStatus{}; },
                            time);
    participant.join("Anna");
    line->open(0, [&] {
        host->send(R"({"type":"greeting","version":1,"checks":false})");
        host->send("{\"type\":\"joined\",\"seat\":0,\"token\":\"" + createSecret() + "\"}");
        host->send(R"({"type":"state","players":[{"name":"Anna","rematch":false},{"name":"Ben","rematch":false}],)"
                   R"("game":{"number":1,"white":0,"from":0,"moves":[],"names":["Anna","Ben"]}})");
    });
    time.advance(0s);
    QVERIFY(participant.isPlaying());
    const core::Move move = *core::readUci(core::Position(), "e2e4");
    QVERIFY(participant.move(move));
    QCOMPARE(movesPlayed(participant.game()->game()), 1);
    host->send(R"({"type":"moveRejected","number":0})");
    time.advance(0s);
    QCOMPARE(movesPlayed(participant.game()->game()), 0);
    QCOMPARE(participant.state(), Participant::State::Joined);
    QVERIFY(participant.move(move)); // and again
}

void TestPlaying::clocksRunOnBothSides()
{
    TestRoom room(TimeControl{60s, 1s});
    room.begin();
    room.time.advance(10s);
    QCOMPARE(room.black.clock(Color::White), 60s); // starts with the first move
    room.play({"e2e4"});
    room.time.advance(10s);
    for (const Player *player : {&room.white, &room.black}) {
        QCOMPARE(player->clock(Color::White), 60s);
        QCOMPARE(player->clock(Color::Black), 50s);
    }
    room.black.delay = 500ms;
    room.black.line->setDelay(500ms);
    QVERIFY(room.black.move("e7e5"));
    room.time.advance(400ms);
    QCOMPARE(room.black.clock(Color::Black), 50s); // The own clock stops at once.
    QCOMPARE(room.white.clock(Color::Black), 49'600ms);
    room.time.advance(600ms);
    // The way to the host counts as time to think.
    QCOMPARE(room.black.clock(Color::Black), 50'500ms);
    QCOMPARE(room.white.clock(Color::Black), 50'500ms);
    QCOMPARE(room.white.clock(Color::White), 59'500ms);
    QCOMPARE(room.black.clock(Color::White), 60s); // corrected with the next news
}

void TestPlaying::timeRunsOut()
{
    TestRoom room(TimeControl{60s});
    room.begin();
    room.play({"e2e4", "e7e5"}, 5s);
    room.time.advance(60s - 1ms);
    QVERIFY(room.white.participant->isPlaying());
    room.time.advance(1ms);
    for (const Player *player : {&room.white, &room.black}) {
        QVERIFY(!player->participant->isPlaying());
        QCOMPARE(player->end(), (GameEnd{EndReason::Time, Color::White}));
        QCOMPARE(player->game().result(), Result::BlackWins);
        QCOMPARE(player->clock(Color::White), 0s);
        QCOMPARE(player->clock(Color::Black), 55s);
    }
}

void TestPlaying::moveAndTimeAtTheSameMoment_data()
{
    QTest::addColumn<int>("arrival");
    QTest::addColumn<bool>("counts");
    QTest::newRow("just in time") << 59'999 << true;
    QTest::newRow("same moment") << 60'000 << false;
    QTest::newRow("on its way") << 60'050 << false;
}

void TestPlaying::moveAndTimeAtTheSameMoment()
{
    QFETCH(int, arrival);
    QFETCH(bool, counts);
    TestRoom room(TimeControl{60s});
    room.begin();
    room.play({"e2e4"});
    room.black.line->setDelay(100ms);
    room.time.advance(milliseconds(arrival - 100));
    QVERIFY(room.black.move("e7e5"));
    QCOMPARE(movesPlayed(room.black.game()), 2);
    room.time.advance(200ms);
    QCOMPARE(room.black.participant->isPlaying(), counts);
    QCOMPARE(room.white.participant->isPlaying(), counts);
    QCOMPARE(movesPlayed(room.black.game()), counts ? 2 : 1);
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
    if (!counts)
        QCOMPARE(room.black.end(), (GameEnd{EndReason::Time, Color::Black}));
}

void TestPlaying::moveMeetsResignation()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5", "g1f3"});
    room.black.line->setDelay(100ms);
    QVERIFY(room.black.move("b8c6"));
    room.white.participant->resign(); // arrives before the move
    room.time.advance(300ms);
    for (const Player *player : {&room.white, &room.black}) {
        QCOMPARE(player->end(), (GameEnd{EndReason::Resignation, Color::White}));
        QCOMPARE(movesPlayed(player->game()), 3);
    }
}

void TestPlaying::drawOffers()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    room.white.participant->agreeToDraw();
    room.settle();
    QCOMPARE(room.black.participant->game()->drawOffer(), Color::White);
    room.black.participant->declineDraw();
    room.settle();
    QVERIFY(!room.white.participant->game()->drawOffer());

    room.white.participant->agreeToDraw();
    room.settle();
    room.play({"e7e5"}); // also declines
    QVERIFY(!room.white.participant->game()->drawOffer());
    QVERIFY(!room.black.participant->game()->drawOffer());
    QVERIFY(room.white.participant->isPlaying());

    room.black.participant->agreeToDraw();
    room.settle();
    room.white.participant->agreeToDraw();
    room.settle();
    QCOMPARE(room.black.end(), GameEnd{EndReason::DrawAgreement});
    QCOMPARE(room.white.game().result(), Result::Draw);
}

void TestPlaying::crossedDrawOffers()
{
    TestRoom room;
    room.white.delay = room.black.delay = 100ms;
    room.begin();
    room.white.participant->agreeToDraw();
    room.black.participant->agreeToDraw();
    room.settle();
    QCOMPARE(room.white.end(), GameEnd{EndReason::DrawAgreement});
    QCOMPARE(room.black.end(), GameEnd{EndReason::DrawAgreement});

    // An offer meets a move that was already on its way. The move was made without knowing it, but it still is one.
    TestRoom other;
    other.white.delay = other.black.delay = 100ms;
    other.begin();
    QVERIFY(other.white.move("e2e4"));
    other.time.advance(1ms);
    other.black.participant->agreeToDraw();
    other.settle();
    QCOMPARE(other.white.participant->game()->drawOffer(), Color::Black);
    QVERIFY(other.white.participant->isPlaying());
}

void TestPlaying::claimsDraw()
{
    TestRoom room;
    room.begin();
    room.play({"g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1"});
    room.black.participant->claimDraw();
    room.settle();
    QVERIFY(room.black.participant->isPlaying());
    room.play({"f6g8"});
    QVERIFY(claimableDraw(room.white.game()).has_value());
    room.white.participant->claimDraw();
    room.settle();
    QCOMPARE(room.black.end(), GameEnd{EndReason::ThreefoldRepetition});
}

void TestPlaying::endsOnTheBoard()
{
    TestRoom stalemate;
    stalemate.begin();
    stalemate.play({"e2e3", "a7a5", "d1h5", "a8a6", "h5a5", "h7h5", "h2h4", "a6h6", "a5c7", "f7f6",
                    "c7d7", "e8f7", "d7b7", "d8d3", "b7b8", "d3h7", "b8c8", "f7g6", "c8e6"});
    QCOMPARE(stalemate.black.end(), GameEnd{EndReason::Stalemate});
    QCOMPARE(stalemate.black.game().result(), Result::Draw);

    TestRoom repetition;
    repetition.begin();
    for (int i = 0; i < 4; ++i)
        repetition.play({"g1f3", "g8f6", "f3g1", "f6g8"});
    QCOMPARE(repetition.white.end(), GameEnd{EndReason::FivefoldRepetition});
    QVERIFY(!repetition.black.participant->isPlaying());
}

void TestPlaying::rematchNeedsBoth()
{
    TestRoom room;
    room.begin();
    room.white.participant->agreeToRematch(); // during a game
    room.settle();
    room.white.participant->resign();
    room.settle();
    QVERIFY(!room.black.participant->players()[0]->wantsRematch);
    room.black.participant->agreeToRematch();
    room.black.participant->agreeToRematch();
    room.settle();
    QVERIFY(room.white.participant->players()[1]->wantsRematch);
    QVERIFY(!room.white.participant->isPlaying());
    room.white.participant->agreeToRematch();
    room.settle();
    QVERIFY(room.white.participant->isPlaying());
    QCOMPARE(room.white.participant->game()->number(), 2);
    QVERIFY(!room.white.participant->players()[1]->wantsRematch);
}

void TestPlaying::leavingLosesTheGame()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.black.participant->leave();
    QCOMPARE(room.black.state(), Participant::State::Closed);
    QVERIFY(!room.black.participant->problem());
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.game().result(), Result::Open);
    QVERIFY(room.black.participant->access().token.isEmpty());
    room.settle();
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Resignation, Color::Black}));
    room.black.participant->leave(); // Nothing happens any more.
}

void TestPlaying::nobodyLosesBeforeBothHaveMoved_data()
{
    QTest::addColumn<int>("moves");
    QTest::newRow("no move") << 0;
    QTest::newRow("only White") << 1;
}

void TestPlaying::nobodyLosesBeforeBothHaveMoved()
{
    QFETCH(int, moves);
    const auto verify = [](const Player &player) {
        QVERIFY(!player.participant->isPlaying());
        QCOMPARE(player.end(), GameEnd{EndReason::Aborted});
        QCOMPARE(player.game().result(), Result::Open);
        QVERIFY(!player.game().isFinished());
    };
    enum { Resign, Leave, StayAway };
    for (const int way : {Resign, Leave, StayAway}) {
        TestRoom room;
        room.begin();
        if (moves)
            room.play({"e2e4"});
        if (way == Resign) {
            room.black.participant->resign();
        } else if (way == Leave) {
            room.black.participant->leave();
        } else {
            room.black.line->cut();
            room.black.reachesHost = false;
            room.time.advance(kAbsenceLimit);
        }
        room.settle();
        verify(room.white);
        if (way != Resign)
            continue;
        verify(room.black);
        room.white.participant->agreeToRematch();
        room.black.participant->agreeToRematch();
        room.settle();
        QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
    }
    // The clock counts as always.
    TestRoom room(TimeControl{60s});
    room.begin();
    room.play({"e2e4"});
    room.time.advance(60s);
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Time, Color::Black}));
    QCOMPARE(room.white.game().result(), Result::WhiteWins);
}

void TestPlaying::ignoresActionsWithoutGame()
{
    TestRoom room;
    room.white.join("Anna");
    room.settle();
    const auto tryEverything = [&](Participant &participant) {
        participant.resign();
        participant.agreeToDraw();
        participant.declineDraw();
        participant.claimDraw();
        room.settle();
    };
    tryEverything(*room.white.participant);
    room.white.participant->agreeToRematch();
    QVERIFY(!room.white.participant->move({}));
    room.settle();
    QCOMPARE(room.white.state(), Participant::State::Joined);
    room.black.join("Ben");
    room.settle();
    QVERIFY(room.white.participant->isPlaying());
    room.white.participant->resign();
    room.settle();
    const GameEnd end{EndReason::Aborted};
    tryEverything(*room.black.participant);
    QVERIFY(!room.white.move("e2e4"));
    QCOMPARE(room.black.end(), end);
    QCOMPARE(room.black.state(), Participant::State::Joined);
}

QTEST_GUILESS_MAIN(TestPlaying)
#include "tst_playing.moc"
