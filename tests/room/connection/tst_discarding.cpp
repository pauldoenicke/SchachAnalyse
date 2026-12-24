// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/room/room_setup.h"

#include "room/protocol/json_format.h"

using namespace room;

namespace {

// Delivers several messages in one go, as real connections do, and goes on using itself afterwards.
class BurstConnection : public Connection
{
public:
    void send(const QByteArray &) override { }
    int deliver(const QByteArrayList &messages)
    {
        for (const QByteArray &message : messages) {
            ++m_delivered;
            emit received(message);
        }
        return m_delivered;
    }
    void lose()
    {
        emit lost();
        ++m_delivered;
    }

private:
    int m_delivered = 0;
};

} // namespace

// The user interface may delete both sides at any time, also in the middle of a signal of their connection.
class TestDiscarding : public QObject
{
    Q_OBJECT

private slots:
    void participantInSignal();
    void participantWithLostConnection();
    void hostInSignal();
    void closesAfterwards();
};

void TestDiscarding::participantInSignal()
{
    SimulatedTime time;
    BurstConnection *connection = nullptr;
    auto *participant = new Participant(
        [&] {
            auto created = std::make_unique<BurstConnection>();
            connection = created.get();
            return created;
        },
        Access{createSecret()}, [] { return AppStatus{}; }, time);
    connect(participant, &Participant::changed, this, [&] { delete participant; });
    emit connection->opened();
    const QByteArray greeting = writeHostMessage(Greeting{});
    QCOMPARE(connection->deliver({greeting, greeting, greeting}), 3);
}

void TestDiscarding::participantWithLostConnection()
{
    SimulatedTime time;
    BurstConnection *connection = nullptr;
    auto *participant = new Participant(
        [&] {
            auto created = std::make_unique<BurstConnection>();
            connection = created.get();
            return created;
        },
        Access{createSecret()}, [] { return AppStatus{}; }, time);
    connect(participant, &Participant::changed, this, [&] { delete participant; });
    connection->lose();
    time.advance(std::chrono::minutes(10));
}

void TestDiscarding::hostInSignal()
{
    SimulatedTime time;
    auto created = std::make_unique<BurstConnection>();
    BurstConnection *connection = created.get();
    std::unique_ptr<RoomHost> host;
    connect(connection, &Connection::received, this, [&] { host.reset(); });
    host = std::make_unique<RoomHost>(RoomTerms{}, createSecret(), time);
    host->add(std::move(created));
    const QByteArray alive = writePlayerMessage(Alive{});
    QCOMPARE(connection->deliver({alive, alive, alive}), 3);
}

void TestDiscarding::closesAfterwards()
{
    TestRoom room;
    room.begin();
    room.black.participant.reset();
    room.settle();
    QVERIFY(room.white.participant->opponentAway().has_value());
    room.host.reset();
    room.settle();
    QCOMPARE(room.white.participant->problem(), RoomProblem::RoomClosed);
}

QTEST_GUILESS_MAIN(TestDiscarding)
#include "tst_discarding.moc"
