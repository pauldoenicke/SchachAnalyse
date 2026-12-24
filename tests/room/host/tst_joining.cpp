// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/room/room_setup.h"

#include "room/protocol/json_format.h"
#include "room/protocol/timing.h"

using namespace room;
using namespace std::chrono_literals;
using State = Participant::State;

namespace {

// Somebody without our app: sends anything and collects the answers.
class Stranger
{
public:
    explicit Stranger(TestRoom &room) : m_room(room), m_line(std::make_shared<MemoryLine>(room.time))
    {
        m_end = m_line->createEnd(0);
        QObject::connect(m_end.get(), &Connection::received, m_end.get(), [this](const QByteArray &bytes) {
            if (const std::optional<HostMessage> message = readHostMessage(bytes))
                received.push_back(*message);
        });
        QObject::connect(m_end.get(), &Connection::lost, m_end.get(), [this] { isLost = true; });
        m_room.host->add(m_line->createEnd(1));
        m_room.settle();
    }

    void send(const QByteArray &bytes)
    {
        m_end->send(bytes);
        m_room.settle();
    }
    void send(const PlayerMessage &message) { send(writePlayerMessage(message)); }
    // The host hears of it after the delay.
    void close(milliseconds delay)
    {
        m_line->setDelay(delay);
        m_end.reset();
    }

    template<typename Message>
    const Message *last() const
    {
        return received.empty() ? nullptr : std::get_if<Message>(&received.back());
    }
    std::optional<Refusal> refusal() const
    {
        const auto *refused = last<Refused>();
        return refused ? std::optional(refused->reason) : std::nullopt;
    }

    std::vector<HostMessage> received;
    bool isLost = false;

private:
    TestRoom &m_room;
    std::shared_ptr<MemoryLine> m_line;
    std::unique_ptr<Connection> m_end;
};

} // namespace

class TestJoining : public QObject
{
    Q_OBJECT

private slots:
    void tellsTermsBeforeJoining();
    void takesTimeToDecide();
    void colors();
    void refusesWrongSecret();
    void limitsWrongSecrets();
    void refusesThird();
    void refusesInvalidNames();
    void refusesOtherVersions_data();
    void refusesOtherVersions();
    void refusesNonsense_data();
    void refusesNonsense();
    void refusesNonsenseOfPlayers();
    void closesSilentConnections();
    void silentConnectionIsLostAtTheSameMoment();
    void limitsStrangers();
    void seatOfAwayPlayerIsFreeWithoutGame();
    void nobodyTakesSeatDuringGame();
    void joinsAfterGame_data();
    void joinsAfterGame();
    void newestConnectionKeepsTheSeat();
    void tellsWhenTheRoomCloses();
    void reportsHostThatCannotBeReached();
    void losesConnectionBeforeJoining();
};

void TestJoining::tellsTermsBeforeJoining()
{
    TestRoom room(TimeControl{3min, 2s});
    room.white.start();
    QCOMPARE(room.white.state(), State::Connecting);
    room.settle();
    QCOMPARE(room.white.state(), State::Invited);
    QCOMPARE(*room.white.participant->greeting(), (Greeting{kProtocolVersion, TimeControl{3min, 2s}, true}));
    QVERIFY(!room.white.participant->isPlaying());
    room.white.participant->join("Anna");
    room.settle();
    QCOMPARE(room.white.state(), State::Joined);
    QVERIFY(!room.white.participant->isPlaying());
    QVERIFY(!room.white.participant->game());

    TestRoom unchecked(std::nullopt, false);
    unchecked.black.start();
    unchecked.settle();
    QCOMPARE(*unchecked.black.participant->greeting(), Greeting{});
}

void TestJoining::takesTimeToDecide()
{
    TestRoom room;
    room.white.start();
    room.time.advance(10min);
    QCOMPARE(room.white.state(), State::Invited);
    room.white.participant->join("Anna");
    room.settle();
    QCOMPARE(room.white.state(), State::Joined);
}

void TestJoining::colors()
{
    const auto firstColor = [](ColorChoice choice) {
        TestRoom room;
        room.host = std::make_unique<RoomHost>(RoomTerms{choice}, room.secret, room.time);
        room.begin();
        if (room.white.color() == room.black.color())
            qFatal("Both have the same color");
        return room.white.color();
    };
    QCOMPARE(firstColor(ColorChoice::White), core::Color::White);
    QCOMPARE(firstColor(ColorChoice::Black), core::Color::Black);
    int white = 0;
    for (int i = 0; i < 200; ++i)
        white += firstColor(ColorChoice::Random) == core::Color::White;
    QVERIFY(white > 40 && white < 160); // Fails by chance less than once in 10^17 runs.
}

void TestJoining::refusesWrongSecret()
{
    TestRoom room;
    Player guest(room.time, room.time, room.host, createSecret());
    guest.join("Eve");
    room.settle();
    QCOMPARE(guest.state(), State::Closed);
    QCOMPARE(guest.participant->problem(), RoomProblem::WrongSecret);
    // It does not try again.
    room.time.advance(1h);
    QCOMPARE(guest.dials, 1);
}

void TestJoining::limitsWrongSecrets()
{
    TestRoom room;
    room.white.join("Anna");
    room.settle();
    for (int i = 0; i < 10; ++i) {
        Stranger stranger(room);
        stranger.send(Join{createSecret(), "Eve"});
        QCOMPARE(stranger.refusal(), Refusal::WrongSecret);
    }
    room.black.join("Ben");
    room.settle();
    QCOMPARE(room.black.participant->problem(), RoomProblem::TooManyAttempts);
    // Whoever has a seat already is not affected.
    room.white.line->cut();
    room.time.advance(5s);
    QCOMPARE(room.white.state(), State::Joined);
}

void TestJoining::refusesThird()
{
    TestRoom room;
    room.begin();
    Player third(room.time, room.time, room.host, room.secret);
    third.join("Eve");
    room.settle();
    QCOMPARE(third.participant->problem(), RoomProblem::RoomFull);
    room.white.participant->resign();
    room.settle();
    third.join("Eve");
    room.settle();
    QCOMPARE(third.participant->problem(), RoomProblem::RoomFull);
    QCOMPARE(room.white.state(), State::Joined);
    QCOMPARE(room.black.state(), State::Joined);
}

void TestJoining::refusesInvalidNames()
{
    TestRoom room;
    room.white.join(QString(21, 'x'));
    room.settle();
    QCOMPARE(room.white.participant->problem(), RoomProblem::InvalidName);
}

void TestJoining::refusesOtherVersions_data()
{
    QTest::addColumn<int>("version");
    QTest::addColumn<RoomProblem>("problem");
    QTest::newRow("newer host") << kProtocolVersion + 1 << RoomProblem::AppOutdated;
    QTest::newRow("older host") << kProtocolVersion - 1 << RoomProblem::HostOutdated;
}

void TestJoining::refusesOtherVersions()
{
    QFETCH(int, version);
    SimulatedTime time;
    const auto line = std::make_shared<MemoryLine>(time);
    const std::unique_ptr<Connection> host = line->createEnd(1);
    Participant participant([&] { return line->createEnd(0); }, Access{createSecret()}, [] { return AppStatus{}; },
                            time);
    participant.join("Anna");
    line->open(0, [&] { host->send(R"({"type":"greeting","version":)" + QByteArray::number(version) + "}"); });
    time.advance(0s);
    QTEST(*participant.problem(), "problem");
    QVERIFY(line->sent[0].isEmpty()); // The secret stays here.
}

void TestJoining::refusesNonsense_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("no JSON") << QByteArray("GET / HTTP/1.1");
    QTest::newRow("too long") << QByteArray(1'000'000, 'x');
    QTest::newRow("move before joining") << writePlayerMessage(MakeMove{0, "e2e4"});
    QTest::newRow("answer before joining") << writePlayerMessage(CheckAnswer{});
    QTest::newRow("leaving before joining") << writePlayerMessage(Leave{});
}

void TestJoining::refusesNonsense()
{
    QFETCH(QByteArray, bytes);
    TestRoom room;
    room.begin();
    Stranger stranger(room);
    stranger.send(bytes);
    QCOMPARE(stranger.refusal(), Refusal::InvalidMessage);
    // Nothing helps any more, and after a while the host closes the connection.
    const std::size_t count = stranger.received.size();
    stranger.send(Join{room.secret, "Eve"});
    QCOMPARE(stranger.received.size(), count);
    room.time.advance(kSilenceLimit);
    QVERIFY(stranger.isLost);
    QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
}

void TestJoining::refusesNonsenseOfPlayers()
{
    TestRoom room;
    room.white.join("Anna");
    room.settle();
    Stranger stranger(room);
    stranger.send(Join{room.secret, "Ben"});
    QVERIFY(stranger.last<CheckQuestion>());
    stranger.send(Join{room.secret, "Ben"}); // twice
    QCOMPARE(stranger.refusal(), Refusal::InvalidMessage);
    QVERIFY(room.white.participant->opponentAway().has_value());
    QVERIFY(room.white.participant->isPlaying());
}

void TestJoining::closesSilentConnections()
{
    TestRoom room;
    Stranger stranger(room);
    room.time.advance(kSilenceLimit - 1ms);
    QVERIFY(!stranger.isLost);
    room.time.advance(1ms);
    QVERIFY(stranger.isLost);
}

void TestJoining::silentConnectionIsLostAtTheSameMoment()
{
    TestRoom room;
    Stranger stranger(room);
    stranger.close(kSilenceLimit);
    room.time.advance(kSilenceLimit);
    room.begin();
    QVERIFY(room.white.participant->isPlaying());
}

void TestJoining::limitsStrangers()
{
    TestRoom room;
    std::vector<std::unique_ptr<Stranger>> strangers;
    for (int i = 0; i < 9; ++i)
        strangers.push_back(std::make_unique<Stranger>(room));
    QVERIFY(strangers[0]->isLost);
    QVERIFY(!strangers[1]->isLost);
    // The room still works.
    room.begin();
    QVERIFY(room.white.participant->isPlaying());
}

void TestJoining::seatOfAwayPlayerIsFreeWithoutGame()
{
    TestRoom room;
    room.white.join("Anna");
    room.settle();
    Player guest(room.time, room.time, room.host, room.secret);
    guest.join("Ben");
    guest.line->cut(); // before the first game
    room.settle();
    guest.participant.reset();
    room.black.join("Ben again");
    room.settle();
    QVERIFY(room.white.participant->isPlaying());
    QCOMPARE(room.white.game().header("Black"), std::string_view("Ben again"));
}

void TestJoining::nobodyTakesSeatDuringGame()
{
    TestRoom room;
    room.begin();
    room.black.participant.reset();
    room.settle();
    QVERIFY(room.white.participant->opponentAway().has_value());
    Player third(room.time, room.time, room.host, room.secret);
    third.join("Eve");
    room.settle();
    QCOMPARE(third.participant->problem(), RoomProblem::RoomFull);
    Stranger stranger(room);
    stranger.send(Join{room.secret, "Eve", createSecret()});
    QCOMPARE(stranger.refusal(), Refusal::SeatLost);
    QVERIFY(room.white.participant->isPlaying());
}

void TestJoining::joinsAfterGame_data()
{
    QTest::addColumn<bool>("leaves");
    QTest::newRow("after leaving") << true;
    QTest::newRow("after closing the app") << false;
}

void TestJoining::joinsAfterGame()
{
    QFETCH(bool, leaves);
    TestRoom room;
    room.begin();
    room.play({"e2e4", "e7e5"});
    room.white.participant->resign();
    room.settle();
    if (leaves)
        room.black.participant->leave();
    else
        room.black.participant.reset();
    room.settle();
    room.black.join("Cleo");
    room.settle();
    // The last game belongs to those who played it, and whoever looks at it is not interrupted.
    QCOMPARE(room.black.state(), State::Joined);
    QVERIFY(!room.black.participant->game());
    QVERIFY(!room.black.participant->fairPlayReport());
    QVERIFY(!room.white.participant->isPlaying());
    QCOMPARE(movesPlayed(room.white.game()), 2);
    QCOMPARE(room.white.game().header("Black"), std::string_view("Ben"));

    room.white.participant->agreeToRematch();
    room.settle();
    QVERIFY(room.black.participant->players()[0]->wantsRematch);
    room.black.participant->agreeToRematch();
    room.settle();
    QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
    QCOMPARE(room.black.color(), core::Color::White);
    QCOMPARE(room.black.game().header("White"), std::string_view("Cleo"));
    room.play({"e2e4", "e7e5"});
    QCOMPARE(room.white.state(), State::Joined);
}

void TestJoining::newestConnectionKeepsTheSeat()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    // The app comes back, but its message is still on the way when it is started once more.
    room.black.delay = 100ms;
    room.black.line->cut();
    room.time.advance(1150ms);
    const std::shared_ptr<MemoryLine> slow = room.black.line;
    slow->setDelay(4s);
    room.time.advance(60ms);
    QCOMPARE(slow->sent[0].size(), 1);
    room.black.delay = 0ms;
    room.black.start();
    room.settle();
    QCOMPARE(room.black.state(), State::Joined);
    room.time.advance(5s);
    QCOMPARE(room.black.state(), State::Joined);
    QVERIFY(!room.white.participant->opponentAway());
    room.play({"e7e5"});
}

void TestJoining::tellsWhenTheRoomCloses()
{
    TestRoom room;
    room.begin();
    room.play({"e2e4"});
    room.host.reset();
    room.settle();
    QCOMPARE(room.black.participant->problem(), RoomProblem::RoomClosed);
    QVERIFY(!room.black.participant->isPlaying());
    QCOMPARE(room.black.game().result(), core::Result::Open);
    QCOMPARE(movesPlayed(room.black.game()), 1);
}

void TestJoining::reportsHostThatCannotBeReached()
{
    TestRoom room;
    room.white.reachesHost = false;
    room.white.join("Anna");
    room.settle();
    QCOMPARE(room.white.participant->problem(), RoomProblem::NotConnected);
    QVERIFY(!room.white.participant->isPlaying());
}

void TestJoining::losesConnectionBeforeJoining()
{
    TestRoom room;
    room.white.delay = 100ms;
    room.white.start();
    room.time.advance(200ms);
    QCOMPARE(room.white.state(), State::Invited);
    room.white.line->cut();
    room.settle();
    QCOMPARE(room.white.participant->problem(), RoomProblem::NotConnected);

    // The host already has the player, but the answer does not arrive.
    room.white.join("Anna");
    room.time.advance(350ms);
    room.white.line->cut();
    room.settle();
    QCOMPARE(room.white.participant->problem(), RoomProblem::NotConnected);
    room.white.delay = 0ms;
    room.begin();
    QVERIFY(room.white.participant->isPlaying() && room.black.participant->isPlaying());
}

QTEST_GUILESS_MAIN(TestJoining)
#include "tst_joining.moc"
