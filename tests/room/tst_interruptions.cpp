// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/core/same_game.h"
#include "tests/room/room_setup.h"

#include "room/protocol/timing.h"

using namespace room;
using namespace std::chrono_literals;
using core::Color;
using core::Result;
using State = Participant::State;

// Lost and frozen connections, apps that are started again, devices that sleep. The lock must hold through all of it.
class TestInterruptions : public QObject
{
    Q_OBJECT

private slots:
    void comesBackBeforeTheGame();
    void comesBackDuringTheGame();
    void clockGoesOn();
    void missesTheEnd();
    void comesBackAfterTheGame();
    void losesConnectionWithRematch();
    void sendsMoveAgain_data();
    void sendsMoveAgain();
    void movesWhileInterrupted();
    void waitsForFrozenConnection();
    void givesUpDeadConnection();
    void absenceEndsTheGame();
    void shortAbsencesDoNotAddUp();
    void bothAway();
    void startsAgain();
    void startsAgainAfterTheEnd();
    void startsAgainWithoutHost();
    void hostDisappears();
    void leavesWhileInterrupted();
    void secondAppTakesOver();
    void guestSleeps();
    void guestComesBackAtOnceAfterSleep_data();
    void guestComesBackAtOnceAfterSleep();
    void hostGivesUpOldConnectionsAfterSleep_data();
    void hostGivesUpOldConnectionsAfterSleep();
    void hostSleeps();
    void hostSleepsForLong_data();
    void hostSleepsForLong();
    void guestDoesNotComeBackAfterSleepOfHost();
    void opponentLeftWhileAway();
};

void TestInterruptions::comesBackBeforeTheGame()
{
    TestRoom room;
    room.white.join("Anna");
    room.settle();
    room.white.line->cut();
    room.settle();
    QCOMPARE(room.white.state(), State::Interrupted);
    room.black.join("Ben");
    room.settle();
    QVERIFY(!room.black.participant->isPlaying()); // not without an opponent
    room.time.advance(1s);
    QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
    QCOMPARE(room.white.participant->seat(), 0);
}

void TestInterruptions::comesBackDuringTheGame()
{
    TestRoom room(TimeControl{3min, 1s});
    room.begin();
    room.play({"e2e4", "e7e5"}, 1s);
    room.black.participant->agreeToDraw();
    room.settle();
    for (Player *player : {&room.black, &room.white}) {
        player->line->cut();
        room.settle();
        QCOMPARE(player->state(), State::Interrupted);
        QVERIFY(player->participant->isPlaying());
        QVERIFY(player->app.analysisLocked);
        room.time.advance(1s);
        QCOMPARE(player->state(), State::Joined);
    }
    QCOMPARE(room.white.participant->game()->drawOffer(), Color::Black);
    room.play({"g1f3", "b8c6"}, 1s);
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
    QVERIFY(!room.white.participant->opponentAway());
}

void TestInterruptions::clockGoesOn()
{
    TestRoom room(TimeControl{60s});
    room.begin();
    room.play({"e2e4"});
    room.black.reachesHost = false;
    room.black.line->cut();
    room.time.advance(40s);
    QCOMPARE(room.white.participant->opponentAway(), 40s);
    QCOMPARE(room.black.clock(Color::Black), 20s);
    room.black.reachesHost = true;
    room.time.advance(8s);
    QCOMPARE(room.black.state(), State::Joined);
    QCOMPARE(room.black.clock(Color::Black), 12s);
    room.black.reachesHost = false;
    room.black.line->cut();
    room.time.advance(12s);
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Time, Color::Black}));
    QVERIFY(room.black.participant->isPlaying()); // does not know yet
    room.black.reachesHost = true;
    room.time.advance(8s);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.end(), room.white.end());
}

void TestInterruptions::missesTheEnd()
{
    TestRoom room;
    room.begin();
    room.play({"f2f3", "e7e5", "g2g4"});
    room.white.line->cut();
    QVERIFY(room.black.move("d8h4"));
    room.settle();
    QVERIFY(!room.black.participant->isPlaying());
    QVERIFY(room.white.participant->isPlaying());
    room.time.advance(1s);
    QVERIFY(!room.white.participant->isPlaying());
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Checkmate, Color::White}));
    QCOMPARE(room.white.participant->fairPlayReport(), room.black.participant->fairPlayReport());
    QVERIFY(room.white.participant->fairPlayReport().has_value());
}

void TestInterruptions::comesBackAfterTheGame()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    room.white.participant->resign();
    room.settle();
    const core::Game game = room.black.game();
    room.black.line->cut();
    room.settle();
    QVERIFY(!room.black.participant->isPlaying());
    room.time.advance(1s);
    QCOMPARE(room.black.state(), State::Joined);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(differenceBetween(room.black.game(), game), QString());
}

void TestInterruptions::losesConnectionWithRematch()
{
    TestRoom room;
    room.begin();
    room.white.participant->resign();
    room.settle();
    room.white.participant->agreeToRematch();
    room.settle();
    room.white.line->cut();
    room.black.participant->agreeToRematch();
    room.time.advance(1s);
    QCOMPARE(room.white.state(), State::Joined);
    QVERIFY(!room.white.participant->isPlaying()); // Whoever was away has to agree again.
    room.white.participant->agreeToRematch();
    room.settle();
    QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
    room.black.line->cut(); // right at the start
    room.time.advance(1s);
    room.play({"e2e4", "e7e5"});
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
}

void TestInterruptions::sendsMoveAgain_data()
{
    QTest::addColumn<int>("cutAfter");
    QTest::newRow("before the host has it") << 50;
    QTest::newRow("before the answer arrives") << 150;
}

void TestInterruptions::sendsMoveAgain()
{
    QFETCH(int, cutAfter);
    TestRoom room(TimeControl{60s});
    room.white.delay = 100ms;
    room.begin();
    QVERIFY(room.white.move("e2e4"));
    room.time.advance(milliseconds(cutAfter));
    room.white.line->cut();
    room.time.advance(10ms);
    QCOMPARE(room.white.state(), State::Interrupted);
    QCOMPARE(movesPlayed(room.white.game()), 1);
    room.time.advance(2s);
    QVERIFY(!room.white.participant->game()->unconfirmedMove());
    QCOMPARE(movesPlayed(room.black.game()), 1);
    room.play({"e7e5"});
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
}

void TestInterruptions::movesWhileInterrupted()
{
    TestRoom room(TimeControl{60s});
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.white.line->cut();
    room.time.advance(500ms);
    QVERIFY(room.white.move("g1f3"));
    QCOMPARE(room.white.clock(Color::White), 59'500ms);
    room.time.advance(500ms);
    QCOMPARE(movesPlayed(room.black.game()), 3);
    QCOMPARE(room.white.clock(Color::White), 59s); // The clock of the host decides.
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
}

void TestInterruptions::waitsForFrozenConnection()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    room.black.line->freeze();
    QVERIFY(room.black.move("e7e5"));
    room.time.advance(kSilenceLimit);
    QCOMPARE(room.black.state(), State::Interrupted);
    QVERIFY(room.black.participant->isPlaying());
    QVERIFY(room.white.participant->opponentAway().has_value());
    room.time.advance(20s);
    room.black.line->thaw();
    room.settle();
    QCOMPARE(room.black.state(), State::Joined);
    QCOMPARE(room.black.dials, 1); // still the same connection
    QVERIFY(!room.white.participant->opponentAway());
    QCOMPARE(movesPlayed(room.white.game()), 2);
    room.play({"g1f3"});
}

void TestInterruptions::givesUpDeadConnection()
{
    TestRoom room;
    room.begin();
    room.black.line->freeze();
    room.time.advance(kDeadLimit + 5s);
    QCOMPARE(room.black.dials, 2);
    QCOMPARE(room.black.state(), State::Joined);
    room.play({"e2e4", "e7e5"});
}

void TestInterruptions::absenceEndsTheGame()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.black.reachesHost = false;
    room.black.line->cut();
    room.time.advance(kAbsenceLimit - 1ms);
    QVERIFY(room.white.participant->isPlaying());
    QCOMPARE(room.white.participant->opponentAway(), kAbsenceLimit - 1ms);
    room.time.advance(1ms);
    QVERIFY(!room.white.participant->isPlaying());
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Abandoned, Color::Black}));
    QCOMPARE(room.white.game().result(), Result::WhiteWins);
    QVERIFY(room.white.game().isFinished());
    // The other one is still locked, but not forever.
    QVERIFY(room.black.participant->isPlaying());
    room.time.advance(kSilenceLimit);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.participant->problem(), RoomProblem::HostUnreachable);
    QVERIFY(room.black.participant->access().token.isEmpty());
    QCOMPARE(room.black.game().result(), Result::Open);
    const int dials = room.black.dials;
    room.time.advance(1h);
    QCOMPARE(room.black.dials, dials);
}

void TestInterruptions::shortAbsencesDoNotAddUp()
{
    TestRoom room;
    room.begin();
    for (int i = 0; i < 5; ++i) {
        room.black.reachesHost = false;
        room.black.line->cut();
        room.time.advance(kAbsenceLimit - 10s);
        room.black.reachesHost = true;
        room.time.advance(9s);
        QCOMPARE(room.black.state(), State::Joined);
    }
    QVERIFY(room.white.participant->isPlaying());
}

void TestInterruptions::bothAway()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.black.line->cut();
    room.black.reachesHost = false;
    room.time.advance(1min);
    room.white.line->cut();
    room.white.reachesHost = false;
    room.time.advance(kAbsenceLimit - 1min);
    room.white.reachesHost = room.black.reachesHost = true;
    room.time.advance(8s);
    for (const Player *player : {&room.white, &room.black}) {
        QCOMPARE(player->state(), State::Joined);
        QCOMPARE(player->end(), GameEnd{EndReason::Abandoned});
        QCOMPARE(player->game().result(), Result::Open);
        QVERIFY(!player->participant->isPlaying());
    }
}

void TestInterruptions::startsAgain()
{
    TestRoom room(TimeControl{3min, 1s});
    room.begin();
    room.play({"e2e4", "e7e5", "g1f3"}, 1s);
    room.black.start();
    QVERIFY(room.black.participant->isPlaying()); // from the first moment
    QVERIFY(room.black.app.analysisLocked);
    QVERIFY(!room.black.participant->game());
    QVERIFY(!room.black.participant->move({}));
    room.settle();
    QCOMPARE(room.black.state(), State::Joined);
    QCOMPARE(room.black.color(), Color::Black);
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
    room.play({"b8c6", "f1b5"}, 1s);
    QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
}

void TestInterruptions::startsAgainAfterTheEnd()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.black.line->cut();
    room.white.participant->resign();
    room.settle();
    room.black.start();
    QVERIFY(room.black.participant->isPlaying());
    room.settle();
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.end(), (GameEnd{EndReason::Resignation, Color::White}));
}

void TestInterruptions::startsAgainWithoutHost()
{
    TestRoom room;
    room.begin();
    room.host.reset(); // without a word, as if it had crashed
    room.black.reachesHost = false;
    room.black.start();
    for (int i = 0; i < 3; ++i) {
        // Starting again and again does not shorten the lock.
        room.time.advance(kAbsenceLimit);
        QVERIFY(room.black.participant->isPlaying());
        room.black.start();
    }
    room.time.advance(kAbsenceLimit + kSilenceLimit + 30s);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.participant->problem(), RoomProblem::HostUnreachable);
}

void TestInterruptions::hostDisappears()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    room.black.line->freeze();
    room.black.reachesHost = false;
    room.host.reset();
    room.time.advance(kAbsenceLimit);
    QVERIFY(room.black.participant->isPlaying());
    room.time.advance(kSilenceLimit + 30s);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(movesPlayed(room.black.game()), 1);
}

void TestInterruptions::leavesWhileInterrupted()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.black.line->cut();
    room.settle();
    room.black.participant->leave();
    QVERIFY(!room.black.participant->isPlaying());
    // There is no way back into the game, so the analysis is of no use.
    QVERIFY(room.black.participant->access().token.isEmpty());
    room.black.join("Ben");
    room.settle();
    QCOMPARE(room.black.participant->problem(), RoomProblem::RoomFull);
    QVERIFY(room.white.participant->isPlaying());
    room.time.advance(kAbsenceLimit);
    QCOMPARE(room.white.end(), (GameEnd{EndReason::Abandoned, Color::Black}));
}

void TestInterruptions::secondAppTakesOver()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    const Access access = room.black.participant->access();
    std::shared_ptr<MemoryLine> line;
    Participant second(
        [&] {
            line = std::make_shared<MemoryLine>(room.time);
            std::unique_ptr<Connection> connection = line->createEnd(0);
            line->open(0, [&] { room.host->add(line->createEnd(1)); });
            return connection;
        },
        access, [] { return AppStatus{true}; }, room.time);
    room.settle();
    QCOMPARE(second.state(), State::Joined);
    QCOMPARE(room.black.participant->problem(), RoomProblem::OpenedElsewhere);
    QVERIFY(!room.white.participant->opponentAway());
    room.time.advance(1min);
    QCOMPARE(second.state(), State::Joined);
    // The game goes on in the other window, so this one stays locked.
    QVERIFY(room.black.participant->isPlaying());
    room.black.participant->leave();
    QVERIFY(room.black.participant->isPlaying());
    QVERIFY(!room.black.move("e7e5"));
    room.black.start();
    room.settle();
    QCOMPARE(room.black.state(), State::Joined);
    QCOMPARE(second.problem(), RoomProblem::OpenedElsewhere);
    room.play({"e7e5"});
}

void TestInterruptions::guestSleeps()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    // The host knows for a long time that the game is over. After waking up, the guest hears about it instead of
    // giving up at once.
    room.black.line->freeze();
    room.time.advance(10s);
    room.white.participant->resign();
    room.time.sleep(10min);
    room.black.line->cut();
    room.time.advance(10s);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.state(), State::Joined);
    QVERIFY(room.black.end().has_value());
}

// Two minutes in the background, as rule H7 demands
void TestInterruptions::guestComesBackAtOnceAfterSleep_data()
{
    QTest::addColumn<bool>("isLost");
    QTest::newRow("the connection seems to be open") << false;
    QTest::newRow("there were attempts to come back before") << true;
}

void TestInterruptions::guestComesBackAtOnceAfterSleep()
{
    QFETCH(bool, isLost);
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    if (isLost) {
        // The pause between two attempts has already grown.
        room.black.reachesHost = false;
        room.black.line->cut();
        room.time.advance(40s);
    } else {
        room.black.line->freeze();
    }
    room.guestDevice.fallAsleep();
    room.time.advance(2min);
    QVERIFY(room.black.participant->isPlaying() && room.white.participant->isPlaying());
    room.black.reachesHost = true;
    const int dials = room.black.dials;
    room.guestDevice.wakeUp();
    room.settle();
    QCOMPARE(room.black.dials, dials + 1);
    QCOMPARE(room.black.state(), State::Joined);
    QVERIFY(!room.white.participant->opponentAway());
    room.play({"g1f3", "b8c6"});
}

// Whoever listens for the guest only makes a new connection once the old one is gone, and nothing else tells the host.
void TestInterruptions::hostGivesUpOldConnectionsAfterSleep_data()
{
    QTest::addColumn<int>("seconds");
    QTest::addColumn<bool>("givesUp");
    QTest::newRow("short enough to go on") << 40 << false;
    QTest::newRow("two minutes") << 120 << true;
}

void TestInterruptions::hostGivesUpOldConnectionsAfterSleep()
{
    QFETCH(int, seconds);
    QFETCH(bool, givesUp);
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    const QPointer<Connection> old = room.black.hostEnd;
    QVERIFY(old);
    room.hostDevice.fallAsleep();
    room.white.line->freeze();
    room.black.line->freeze();
    room.black.reachesHost = false;
    room.time.advance(std::chrono::seconds(seconds));
    room.hostDevice.wakeUp();
    room.white.line->thaw();
    room.settle();
    QCOMPARE(old.isNull(), givesUp);
    room.black.reachesHost = true;
    room.black.line->thaw();
    room.time.advance(10s);
    QCOMPARE(room.black.state(), State::Joined);
    QCOMPARE(room.white.state(), State::Joined);
    room.play({"g1f3", "b8c6"});
}

void TestInterruptions::hostSleeps()
{
    TestRoom room(TimeControl{60s});
    room.begin();
    room.play({"e2e4"});
    room.time.advance(10s);
    room.time.sleep(4min);
    room.time.advance(1s);
    // Nobody could move in the meantime, so nobody loses.
    for (const Player *player : {&room.white, &room.black}) {
        QVERIFY(player->participant->isPlaying());
        QVERIFY(player->clock(Color::Black) <= 50s && player->clock(Color::Black) >= 44s);
    }
    room.time.advance(10s);
    room.play({"e7e5"});
    QCOMPARE(room.white.clock(Color::Black), room.black.clock(Color::Black));
}

void TestInterruptions::hostSleepsForLong_data()
{
    QTest::addColumn<int>("minutes");
    QTest::newRow("the guest comes back") << 4;
    QTest::newRow("the guest has given up") << 6;
}

void TestInterruptions::hostSleepsForLong()
{
    QFETCH(int, minutes);
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.time.advance(3s);
    room.hostSleeps(std::chrono::minutes(minutes));
    room.time.advance(15s);
    if (minutes == 4) {
        QCOMPARE(room.black.state(), State::Joined);
        room.play({"g1f3", "b8c6"});
        // From now on, being away is the own fault again.
        room.black.line->cut();
        room.black.reachesHost = false;
        room.time.advance(kAbsenceLimit);
        QCOMPARE(room.white.end(), (GameEnd{EndReason::Abandoned, Color::Black}));
        return;
    }
    QCOMPARE(room.black.participant->problem(), RoomProblem::HostUnreachable);
    QCOMPARE(room.black.game().result(), Result::Open);
    QCOMPARE(room.white.end(), GameEnd{EndReason::Abandoned});
    QCOMPARE(room.white.game().result(), Result::Open);
}

void TestInterruptions::guestDoesNotComeBackAfterSleepOfHost()
{
    // The guest had only a few seconds left when the host woke up.
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.hostSleeps(kAbsenceLimit - 10s);
    room.black.reachesHost = false;
    room.time.advance(kAbsenceLimit + 1s);
    QCOMPARE(room.black.participant->problem(), RoomProblem::HostUnreachable);
    QCOMPARE(room.white.end(), GameEnd{EndReason::Abandoned});
}

void TestInterruptions::opponentLeftWhileAway()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.black.line->cut();
    room.white.participant->leave();
    room.settle();
    room.white.join("Cleo"); // already somebody else in the other seat
    room.settle();
    room.black.start();
    room.settle();
    QCOMPARE(room.black.state(), State::Joined);
    QCOMPARE(room.black.end(), (GameEnd{EndReason::Resignation, Color::White}));
    QCOMPARE(room.black.game().header("White"), std::string_view("Anna"));
    QVERIFY(room.black.participant->fairPlayReport().has_value());
    QVERIFY(!room.white.participant->game());
}

QTEST_GUILESS_MAIN(TestInterruptions)
#include "tst_interruptions.moc"
