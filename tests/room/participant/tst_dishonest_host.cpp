// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/room/room_setup.h"

#include "room/protocol/json_format.h"

using namespace room;
using namespace std::chrono_literals;
using core::Color;

// A changed app as the host. Whatever it claims, the participant notices what cannot be true.
class TestDishonestHost : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void refusesImpossibleGames_data();
    void refusesImpossibleGames();
    void acceptsHonestNews();
    void cannotChangeTheFinishedGame_data();
    void cannotChangeTheFinishedGame();
    void cannotForgetAfterReturn();
    void refusesMessagesAtTheWrongTime_data();
    void refusesMessagesAtTheWrongTime();
    void cannotSwitchChecksOnLater();
    void highestGameNumber();

private:
    void openLine();
    void send(const HostMessage &message)
    {
        m_host->send(writeHostMessage(message));
        m_time.advance({});
    }
    void sendGame(GameState game)
    {
        game.names = {"Anna", "Host"};
        send(RoomState{{PlayerState{"Anna"}, PlayerState{"Host"}}, game});
    }

    SimulatedTime m_time;
    bool m_checks;
    QByteArray m_token;
    std::shared_ptr<MemoryLine> m_line;
    std::unique_ptr<Connection> m_host;
    std::unique_ptr<Participant> m_participant;
};

// Anna has White and has played 1. e4, the host answered 1... e5.
void TestDishonestHost::init()
{
    m_checks = false;
    m_token = createSecret();
    m_participant = std::make_unique<Participant>(
        [this] {
            m_line = std::make_shared<MemoryLine>(m_time);
            m_line->open(0, [this] { openLine(); });
            return m_line->createEnd(0);
        },
        Access{createSecret()}, [] { return AppStatus{true}; }, m_time);
    m_participant->join("Anna");
    m_time.advance({});
    sendGame({1, 0, 0, {}, {}, ClockTimes{60s, 60s}});
    QVERIFY(m_participant->move(*core::readUci(core::Position(), "e2e4")));
    sendGame({1, 0, 0, {"e2e4", "e7e5"}, {60s, 58s}, ClockTimes{60s, 58s}});
    QCOMPARE(m_participant->state(), Participant::State::Joined);
    QCOMPARE(movesPlayed(m_participant->game()->game()), 2);
}

void TestDishonestHost::openLine()
{
    m_host = m_line->createEnd(1);
    m_host->send(writeHostMessage(Greeting{kProtocolVersion, TimeControl{60s}, m_checks}));
    m_host->send(writeHostMessage(Joined{m_token, 0}));
}

void TestDishonestHost::refusesImpossibleGames_data()
{
    QTest::addColumn<GameState>("game");
    const ClockTimes clock{60s, 58s};
    const auto end = [&](GameEnd end) {
        GameState game{1, 0, 2, {}, {}, clock};
        game.end = end;
        return game;
    };
    QTest::newRow("moves for us") << GameState{1, 0, 2, {"g1f3"}, {60s}, clock};
    QTest::newRow("forgets a move") << GameState{1, 0, 0, {"e2e4"}, {60s}, clock};
    QTest::newRow("changes a move") << GameState{1, 0, 0, {"e2e4", "c7c5"}, {60s, 58s}, clock};
    QTest::newRow("changes a time") << GameState{1, 0, 0, {"e2e4", "e7e5"}, {60s, 59s}, clock};
    QTest::newRow("leaves out moves") << GameState{1, 0, 3, {"b8c6"}, {58s}, clock};
    QTest::newRow("changes colors") << GameState{1, 1, 2, {}, {}, clock};
    QTest::newRow("begins a new game") << GameState{2, 1, 0, {}, {}, ClockTimes{60s, 60s}};
    QTest::newRow("takes away the clock") << GameState{1, 0, 2};
    QTest::newRow("claims mate") << end({EndReason::Checkmate, Color::White});
    QTest::newRow("claims stalemate") << end({EndReason::Stalemate});
    QTest::newRow("claims repetition") << end({EndReason::ThreefoldRepetition});
    QTest::newRow("time of the wrong player") << end({EndReason::Time, Color::Black});
    QTest::newRow("nobody resigned") << end({EndReason::Resignation});
}

void TestDishonestHost::refusesImpossibleGames()
{
    QFETCH(GameState, game);
    sendGame(game);
    QCOMPARE(m_participant->state(), Participant::State::Closed);
    QCOMPARE(m_participant->problem(), RoomProblem::ImpossibleGame);
    // The moves so far stay.
    QCOMPARE(movesPlayed(m_participant->game()->game()), 2);
    QCOMPARE(m_participant->game()->game().result(), core::Result::Open);
    QVERIFY(m_participant->access().token.isEmpty());
}

void TestDishonestHost::acceptsHonestNews()
{
    QVERIFY(m_participant->move(*core::readUci(lastPosition(m_participant->game()->game()), "g1f3")));
    sendGame({1, 0, 2, {"g1f3", "b8c6"}, {59s, 57s}, ClockTimes{59s, 57s}});
    QCOMPARE(m_participant->state(), Participant::State::Joined);
    // An illegal move of the host after a legal one of ours
    QVERIFY(m_participant->move(*core::readUci(lastPosition(m_participant->game()->game()), "f1b5")));
    sendGame({1, 0, 4, {"f1b5", "e8e6"}, {58s, 57s}, ClockTimes{59s, 57s}});
    QCOMPARE(m_participant->problem(), RoomProblem::ImpossibleGame);
    QCOMPARE(movesPlayed(m_participant->game()->game()), 5);
}

void TestDishonestHost::cannotChangeTheFinishedGame_data()
{
    QTest::addColumn<GameState>("game");
    GameState otherReason{1, 0, 2, {}, {}, ClockTimes{60s, 58s}};
    otherReason.end = GameEnd{EndReason::Resignation, Color::White};
    GameState moreMoves = otherReason;
    moreMoves.end = GameEnd{EndReason::Resignation, Color::Black};
    moreMoves.moves = {"g1f3"};
    moreMoves.left = {60s};
    QTest::newRow("other result") << otherReason;
    QTest::newRow("goes on") << GameState{1, 0, 2, {}, {}, ClockTimes{60s, 58s}};
    QTest::newRow("more moves") << moreMoves;
    QTest::newRow("skips a game") << GameState{3, 1, 0, {}, {}, ClockTimes{60s, 60s}};
    QTest::newRow("same colors again") << GameState{2, 0, 0, {}, {}, ClockTimes{60s, 60s}};
}

void TestDishonestHost::cannotChangeTheFinishedGame()
{
    QFETCH(GameState, game);
    GameState end{1, 0, 2, {}, {}, ClockTimes{60s, 58s}};
    end.end = GameEnd{EndReason::Resignation, Color::Black};
    sendGame(end);
    QVERIFY(!m_participant->isPlaying());
    QCOMPARE(m_participant->state(), Participant::State::Joined);
    sendGame(game);
    QCOMPARE(m_participant->problem(), RoomProblem::ImpossibleGame);
    QCOMPARE(m_participant->game()->game().result(), core::Result::WhiteWins);
}

void TestDishonestHost::cannotForgetAfterReturn()
{
    m_line->cut();
    m_time.advance(1s);
    QCOMPARE(m_participant->state(), Participant::State::Joined);
    sendGame({1, 0, 0, {}, {}, ClockTimes{60s, 60s}});
    QCOMPARE(m_participant->problem(), RoomProblem::ImpossibleGame);
}

void TestDishonestHost::refusesMessagesAtTheWrongTime_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("nonsense") << QByteArray("{}");
    QTest::newRow("second greeting") << writeHostMessage(Greeting{kProtocolVersion, TimeControl{60s}, false});
    QTest::newRow("second seat") << writeHostMessage(Joined{createSecret(), 1});
    QTest::newRow("empty room") << writeHostMessage(RoomState{});
    QTest::newRow("no game any more")
        << writeHostMessage(RoomState{{PlayerState{"Anna"}, PlayerState{"Host"}}, std::nullopt});
    QTest::newRow("report during the game") << writeHostMessage(FairPlayReport{});
}

void TestDishonestHost::refusesMessagesAtTheWrongTime()
{
    QFETCH(QByteArray, bytes);
    m_host->send(bytes);
    m_time.advance({});
    QCOMPARE(m_participant->problem(), RoomProblem::InvalidMessage);
}

void TestDishonestHost::cannotSwitchChecksOnLater()
{
    // Without checks in the greeting, there is no answer.
    const qsizetype sent = m_line->sent[0].size();
    send(CheckQuestion{createSecret()});
    QCOMPARE(m_line->sent[0].size(), sent);
    QCOMPARE(m_participant->state(), Participant::State::Joined);
    // Another greeting after a lost connection is not what the player has agreed to.
    m_checks = true;
    m_line->cut();
    m_time.advance(1s);
    QCOMPARE(m_participant->problem(), RoomProblem::InvalidMessage);
}

void TestDishonestHost::highestGameNumber()
{
    // The number of the next game has to fit as well.
    m_host->send(QByteArray(R"({"type":"state","players":[{"name":"Anna","rematch":false},null],"game":)"
                            R"({"number":2147483647,"white":0,"from":0,"moves":[],"names":["Anna","Host"]}})"));
    m_time.advance({});
    QCOMPARE(m_participant->problem(), RoomProblem::InvalidMessage);
}

QTEST_GUILESS_MAIN(TestDishonestHost)
#include "tst_dishonest_host.moc"
