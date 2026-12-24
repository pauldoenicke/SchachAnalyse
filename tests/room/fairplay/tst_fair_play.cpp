// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/room/room_setup.h"

#include "room/fairplay/game_digest.h"
#include "room/fairplay/referee.h"
#include "room/protocol/json_format.h"
#include "room/protocol/timing.h"

#include <QSet>

#include <limits>
#include <random>

using namespace room;
using namespace std::chrono_literals;
using core::Color;

class TestFairPlay : public QObject
{
    Q_OBJECT

private slots:
    void honestGame_data();
    void honestGame();
    void honestGameWithInterruptions();
    void honestGameWithSleep();
    void reportsAnalysis();
    void reportsBackground();
    void countsBackgroundAfterRestart();
    void switchedOff();
    void questionsDiffer();

    void acceptsAnswer();
    void differentGame_data();
    void differentGame();
    void differentClock();
    void repeatedAnswer();
    void answerForOtherPlayer();
    void lateAndMissingAnswers();
    void lostConnectionIsNoHint();
    void sleepOfTheHostIsNoHint();
    void huge();
    void digestDependsOnEverything();
    void nonsenseNeverEndsTheGame();
};

namespace {

// Resigns and returns the report of both sides, which has to be the same.
FairPlayReport finish(TestRoom &room)
{
    room.white.participant->resign();
    room.time.advance(room.white.delay + room.black.delay + 10s);
    if (!room.white.participant->fairPlayReport()
        || room.white.participant->fairPlayReport() != room.black.participant->fairPlayReport())
        qFatal("Both sides need the same report");
    return *room.white.participant->fairPlayReport();
}

void verifyClean(const PlayerChecks &checks)
{
    QVERIFY(!hasHints(checks));
    QCOMPARE(checks.late, 0);
}

// Honest answer of somebody who knows this game
CheckAnswer answerTo(const CheckQuestion &question, const LiveGame &game, milliseconds now)
{
    const int moves = movesPlayed(game.game());
    CheckAnswer answer{question.nonce, moves, gameDigest(question.nonce, game.game(), moves)};
    if (game.clock())
        answer.clock = game.clock()->left(now);
    return answer;
}

struct Fixture
{
    Fixture()
    {
        game.play(Color::White, 0, "e2e4", 0s);
        game.play(Color::Black, 1, "e7e5", 1s);
    }
    LiveGame game{TimeControl{10min}};
    FairPlayReferee referee{0s};
};

} // namespace

void TestFairPlay::honestGame_data()
{
    QTest::addColumn<int>("delay"); // of every message
    QTest::newRow("fast") << 0;
    QTest::newRow("normal") << 60;
    QTest::newRow("slow") << 2'000;
    QTest::newRow("very slow") << 7'000;
}

void TestFairPlay::honestGame()
{
    QFETCH(int, delay);
    TestRoom room(TimeControl{3h, 3s});
    room.black.delay = milliseconds(delay);
    room.begin();
    const char *moves[] = {"g1f3", "g8f6", "f3g1", "f6g8"};
    for (int i = 0; i < 15; ++i) {
        room.time.advance(milliseconds(1'700 * i)); // at all kinds of moments
        QVERIFY(room.toMove().move(moves[i % 4]));
        room.settle();
    }
    const FairPlayReport report = finish(room);
    for (const PlayerChecks &checks : report.players) {
        verifyClean(checks);
        QVERIFY(checks.answered >= 8);
    }
}

void TestFairPlay::honestGameWithInterruptions()
{
    TestRoom room(TimeControl{3h});
    room.white.delay = room.black.delay = 200ms;
    room.begin();
    std::mt19937 random(3);
    const char *moves[] = {"g1f3", "g8f6", "f3g1", "f6g8"};
    for (int i = 0; i < 15; ++i) {
        Player &player = random() % 2 ? room.white : room.black;
        switch (random() % 4) {
        case 0:
            player.line->cut();
            break;
        case 1:
            player.reachesHost = false;
            player.line->cut();
            break;
        case 2:
            player.line->freeze();
            break;
        default:
            break;
        }
        room.time.advance(milliseconds(random() % 100'000));
        player.reachesHost = true;
        player.line->thaw();
        room.time.advance(milliseconds(10'000 + random() % 20'000));
        QVERIFY(room.white.participant->isPlaying());
        QVERIFY(room.toMove().move(moves[i % 4]));
        room.settle();
    }
    const FairPlayReport report = finish(room);
    for (const PlayerChecks &checks : report.players) {
        QVERIFY(!hasHints(checks));
        QVERIFY(checks.answered > 10);
    }
}

void TestFairPlay::honestGameWithSleep()
{
    TestRoom room(TimeControl{3h});
    room.begin();
    room.play({"e2e4"});
    for (int i = 0; i < 20; ++i) {
        room.time.advance(milliseconds(7'300));
        room.time.sleep(milliseconds(3'000 * i));
        room.time.advance(30s);
    }
    const FairPlayReport report = finish(room);
    QVERIFY(!hasHints(report.players[0]));
    QVERIFY(!hasHints(report.players[1]));
}

void TestFairPlay::reportsAnalysis()
{
    TestRoom room;
    room.begin();
    room.black.cheats = true;
    room.play({"e2e4", "e7e5"});
    room.time.advance(45s);
    QVERIFY(room.white.participant->isPlaying()); // The game just goes on.
    const FairPlayReport report = finish(room);
    verifyClean(report.players[0]);
    QCOMPARE(report.players[1].analysisUnlocked, 2);
    QVERIFY(hasHints(report.players[1]));
}

void TestFairPlay::reportsBackground()
{
    TestRoom room;
    room.white.join("Anna");
    room.settle();
    room.white.app.timesInBackground = 5; // before the game, so it does not count
    room.white.app.timeInBackground = 1h;
    room.black.join("Ben");
    room.settle();
    room.white.app.timesInBackground += 2;
    room.white.app.timeInBackground += 7s;
    room.time.advance(20s);
    room.white.app.timesInBackground += 1;
    room.white.app.timeInBackground += 1s;
    room.time.advance(20s);
    const FairPlayReport report = finish(room);
    QCOMPARE(report.players[0].timesInBackground, 3);
    QCOMPARE(report.players[0].timeInBackground, 8s);
    QVERIFY(hasHints(report.players[0]));
    verifyClean(report.players[1]);
}

void TestFairPlay::countsBackgroundAfterRestart()
{
    TestRoom room;
    room.begin();
    room.black.app.timesInBackground = 2;
    room.black.app.timeInBackground = 9s;
    room.time.advance(20s);
    room.black.start(); // counts from zero again
    room.settle();
    room.black.app.timesInBackground = 1;
    room.black.app.timeInBackground = 2s;
    room.time.advance(20s);
    const FairPlayReport report = finish(room);
    QCOMPARE(report.players[1].timesInBackground, 3);
    QCOMPARE(report.players[1].timeInBackground, 11s);
}

void TestFairPlay::switchedOff()
{
    TestRoom room(std::nullopt, false);
    room.begin();
    room.black.cheats = true;
    room.play({"e2e4"});
    room.time.advance(2min);
    room.white.participant->resign();
    room.settle();
    QVERIFY(!room.white.participant->isPlaying());
    QVERIFY(!room.white.participant->fairPlayReport());
    QVERIFY(!room.black.participant->fairPlayReport());
    for (const QByteArray &message : room.black.line->sent[0] + room.black.line->sent[1])
        QVERIFY(!message.contains("answer") && !message.contains("question"));
}

void TestFairPlay::questionsDiffer()
{
    Fixture test;
    QSet<QByteArray> nonces;
    for (int i = 0; i < 100; ++i)
        nonces.insert(test.referee.ask(Color::White, test.game, 1s).nonce);
    QCOMPARE(nonces.size(), 100);
}

void TestFairPlay::acceptsAnswer()
{
    Fixture test;
    const CheckQuestion question = test.referee.ask(Color::White, test.game, 2s);
    const CheckAnswer answer = answerTo(question, test.game, 2s);
    // Two moves were made while the answer was on its way.
    test.game.play(Color::White, 2, "g1f3", 3s);
    test.game.play(Color::Black, 3, "b8c6", 4s);
    test.referee.check(Color::White, answer, test.game, 5s);
    const PlayerChecks checks = test.referee.finish(5s).players[0];
    verifyClean(checks);
    QCOMPARE(checks.answered, 1);
}

void TestFairPlay::differentGame_data()
{
    QTest::addColumn<int>("moves");
    QTest::addColumn<bool>("changesDigest");
    QTest::newRow("other moves") << 2 << true;
    QTest::newRow("too few") << 1 << false;
    QTest::newRow("too many") << 3 << false;
    QTest::newRow("far too many") << 18'000 << false;
}

void TestFairPlay::differentGame()
{
    QFETCH(int, moves);
    QFETCH(bool, changesDigest);
    Fixture test;
    CheckAnswer answer = answerTo(test.referee.ask(Color::Black, test.game, 2s), test.game, 2s);
    answer.moves = moves;
    if (changesDigest) {
        LiveGame other(std::nullopt);
        other.play(Color::White, 0, "d2d4", 0s);
        other.play(Color::Black, 1, "d7d5", 0s);
        answer.digest = gameDigest(answer.nonce, other.game(), 2);
    } else if (moves == 1) {
        answer.digest = gameDigest(answer.nonce, test.game.game(), 1);
    }
    test.referee.check(Color::Black, answer, test.game, 3s);
    const FairPlayReport report = test.referee.finish(3s);
    QCOMPARE(report.players[1].differentGame, 1);
    QCOMPARE(report.players[1].answered, 1);
    verifyClean(report.players[0]);
    QVERIFY(!test.game.end());
}

void TestFairPlay::differentClock()
{
    const auto differs = [](milliseconds difference, milliseconds roundTrip) {
        Fixture test;
        CheckAnswer answer = answerTo(test.referee.ask(Color::White, test.game, 10s), test.game, 10s);
        (*answer.clock)[0] += difference;
        test.referee.check(Color::White, answer, test.game, 10s + roundTrip);
        return test.referee.finish(10s + roundTrip).players[0].differentClock == 1;
    };
    QVERIFY(!differs(0s, 0s));
    QVERIFY(!differs(0s, 25s));
    QVERIFY(!differs(2s, 0s));
    QVERIFY(differs(3s, 0s));
    QVERIFY(differs(-3s, 0s));
    QVERIFY(differs(1min, 5s));

    Fixture test;
    CheckAnswer answer = answerTo(test.referee.ask(Color::White, test.game, 10s), test.game, 10s);
    answer.clock.reset();
    test.referee.check(Color::White, answer, test.game, 10s);
    QCOMPARE(test.referee.finish(10s).players[0].differentClock, 1);
}

void TestFairPlay::repeatedAnswer()
{
    Fixture test;
    const CheckAnswer old = answerTo(test.referee.ask(Color::White, test.game, 2s), test.game, 2s);
    test.referee.check(Color::White, old, test.game, 2s);
    test.referee.check(Color::White, old, test.game, 3s); // simply again
    const CheckQuestion question = test.referee.ask(Color::White, test.game, 4s);
    test.referee.check(Color::White, old, test.game, 4s); // instead of a new one
    CheckAnswer renamed = old; // or dressed up as a new one
    renamed.nonce = question.nonce;
    test.referee.check(Color::White, renamed, test.game, 5s);
    const PlayerChecks checks = test.referee.finish(5s).players[0];
    QCOMPARE(checks.invalidAnswers, 2);
    QCOMPARE(checks.differentGame, 1);
}

void TestFairPlay::answerForOtherPlayer()
{
    Fixture test;
    const CheckAnswer answer = answerTo(test.referee.ask(Color::White, test.game, 2s), test.game, 2s);
    test.referee.check(Color::Black, answer, test.game, 2s);
    QCOMPARE(test.referee.finish(2s).players[1].invalidAnswers, 1);
}

void TestFairPlay::lateAndMissingAnswers()
{
    Fixture test;
    const CheckQuestion first = test.referee.ask(Color::White, test.game, 0s);
    test.referee.ask(Color::White, test.game, 20s);
    test.referee.ask(Color::White, test.game, 40s);
    test.referee.check(Color::White, answerTo(first, test.game, 1s), test.game, 45s);
    const PlayerChecks checks = test.referee.finish(50s).players[0];
    QCOMPARE(checks.answered, 0);
    QCOMPARE(checks.late, 1);
    QCOMPARE(checks.missing, 1); // The last question is too young to miss its answer.
    QCOMPARE(checks.differentClock, 0);
    QVERIFY(hasHints(checks));
}

void TestFairPlay::lostConnectionIsNoHint()
{
    Fixture test;
    const CheckQuestion question = test.referee.ask(Color::White, test.game, 0s);
    test.referee.excuse(Color::White, 15s);
    test.referee.excuse(Color::White, 35s); // heard for a moment and away again
    test.referee.check(Color::White, answerTo(question, test.game, 0s), test.game, 50s); // arrives after all
    test.referee.ask(Color::White, test.game, 50s);
    test.referee.excuse(Color::White, 65s);
    test.referee.excuse(Color::White, 85s);
    test.referee.forgetQuestions(Color::White, 110s);
    test.referee.ask(Color::Black, test.game, 100s);
    test.referee.forgetQuestions(Color::Black, 110s);
    QCOMPARE(test.referee.nextQuestionAt(Color::Black), 110s);
    const FairPlayReport report = test.referee.finish(200s);
    QVERIFY(!hasHints(report.players[0]));
    QCOMPARE(report.players[0].late, 1);
    verifyClean(report.players[1]);
}

void TestFairPlay::sleepOfTheHostIsNoHint()
{
    // The time of the host stands still, but the app has let the clock run on for three seconds before its answer.
    Fixture test;
    CheckAnswer answer = answerTo(test.referee.ask(Color::White, test.game, 10s), test.game, 10s);
    (*answer.clock)[0] -= 3s;
    test.referee.ask(Color::Black, test.game, 10s);
    test.referee.addSleep(40s);
    test.referee.check(Color::White, answer, test.game, 10s);
    const FairPlayReport report = test.referee.finish(11s);
    QVERIFY(!hasHints(report.players[0]));
    QVERIFY(!hasHints(report.players[1]));
}

void TestFairPlay::huge()
{
    // Whatever a changed app claims, the other side still understands the report.
    Fixture test;
    for (int i = 0; i < 4; ++i) {
        CheckAnswer answer = answerTo(test.referee.ask(Color::White, test.game, 2s), test.game, 2s);
        answer.timesInBackground = i % 2 ? 5 : std::numeric_limits<int>::max();
        answer.timeInBackground = milliseconds(answer.timesInBackground);
        test.referee.check(Color::White, answer, test.game, 2s);
    }
    const FairPlayReport report = test.referee.finish(2s);
    const std::optional<HostMessage> message = readHostMessage(writeHostMessage(report));
    QVERIFY(message.has_value());
    QCOMPARE(std::get<FairPlayReport>(*message), report);
}

void TestFairPlay::digestDependsOnEverything()
{
    Fixture test;
    const core::Game &game = test.game.game();
    const QByteArray digest = gameDigest("a", game, 2);
    QCOMPARE(gameDigest("a", game, 2), digest);
    QVERIFY(gameDigest("b", game, 2) != digest);
    QVERIFY(gameDigest("a", game, 1) != digest);
    QVERIFY(gameDigest("a", core::Game(lastPosition(game)), 0) != gameDigest("a", game, 0));
}

void TestFairPlay::nonsenseNeverEndsTheGame()
{
    TestRoom room;
    room.begin();
    // An app that only answers nonsense, by hand on a line of its own
    const Access access = room.black.participant->access();
    const auto line = std::make_shared<MemoryLine>(room.time);
    const std::unique_ptr<Connection> app = line->createEnd(0);
    room.host->add(line->createEnd(1));
    app->send(writePlayerMessage(Join{access.secret, "", access.token}));
    for (int i = 0; i < 12; ++i) {
        app->send(i % 2 ? R"({"type":"answer","moves":"many"})" : R"({"type":"answer"})");
        room.time.advance(10s);
    }
    QVERIFY(room.white.participant->isPlaying());
    QVERIFY(!room.white.participant->opponentAway());
    room.white.participant->resign();
    room.settle();
    const PlayerChecks checks = room.white.participant->fairPlayReport()->players[1];
    QCOMPARE(checks.invalidAnswers, 12);
    QVERIFY(checks.missing >= 4);
    QVERIFY(!hasHints(room.white.participant->fairPlayReport()->players[0]));
}

QTEST_GUILESS_MAIN(TestFairPlay)
#include "tst_fair_play.moc"
