// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/core/same_game.h"
#include "tests/room/room_setup.h"

#include "room/protocol/json_format.h"

#include <QSet>

#include <random>

using namespace room;
using namespace std::chrono_literals;

// Random, but the same on every run.
class TestRandom : public QObject
{
    Q_OBJECT

private slots:
    void nonsenseToTheHost();
    void nonsenseToTheParticipant();
    void games_data();
    void games();
};

namespace {

std::size_t below(std::mt19937 &random, std::size_t limit)
{
    // The values of uniform_int_distribution depend on the standard library.
    return random() % limit;
}

QByteArray damaged(QByteArray bytes, std::mt19937 &random)
{
    static const QByteArray alphabet = "{}[]\",:0123456789-.eE\\untrfalsw";
    for (std::size_t changes = below(random, 4); changes > 0 && !bytes.isEmpty(); --changes) {
        const qsizetype at = static_cast<qsizetype>(below(random, static_cast<std::size_t>(bytes.size())));
        switch (below(random, 4)) {
        case 0:
            bytes[at] = alphabet[static_cast<qsizetype>(below(random, static_cast<std::size_t>(alphabet.size())))];
            break;
        case 1:
            bytes.remove(at, 1 + static_cast<qsizetype>(below(random, 10)));
            break;
        case 2:
            bytes.insert(at, bytes.mid(static_cast<qsizetype>(below(random, 20)), 12));
            break;
        default:
            bytes[at] = static_cast<char>(random() & 0xFF);
        }
    }
    return bytes;
}

} // namespace

void TestRandom::nonsenseToTheHost()
{
    std::mt19937 random(11);
    int games = 0;
    for (int round = 0; round < 150; ++round) {
        TestRoom room(round % 2 ? std::optional(TimeControl{60s}) : std::nullopt);
        room.white.join("Anna");
        room.settle();
        const auto line = std::make_shared<MemoryLine>(room.time);
        QByteArray token = createSecret();
        const std::unique_ptr<Connection> app = line->createEnd(0);
        connect(app.get(), &Connection::received, app.get(), [&](const QByteArray &bytes) {
            const std::optional<HostMessage> message = readHostMessage(bytes);
            QVERIFY(message.has_value());
            if (const auto *joined = std::get_if<Joined>(&*message))
                token = joined->token;
        });
        room.host->add(line->createEnd(1));
        if (round % 5)
            app->send(writePlayerMessage(Join{room.secret, "Eve"}));
        for (int i = 0; i < 40; ++i) {
            const core::Position position
                = room.white.participant->game() ? lastPosition(room.white.game()) : core::Position();
            const std::vector<core::Move> moves = position.legalMoves();
            const std::string move
                = moves.empty() ? "e2e4" : core::writeUci(moves[below(random, moves.size())]);
            const PlayerMessage messages[] = {
                Alive{},
                CheckAnswer{createSecret(), 3, "digest", ClockTimes{1s, 1s}},
                Join{below(random, 2) ? room.secret : createSecret(), "Eve", below(random, 2) ? token : QByteArray()},
                MakeMove{static_cast<int>(below(random, 4)), move},
                MakeMove{room.white.participant->game() ? movesPlayed(room.white.game()) : 0, move},
                Resign{}, AgreeToDraw{}, DeclineDraw{}, ClaimDraw{}, AgreeToRematch{}, Leave{},
            };
            const QByteArray bytes = writePlayerMessage(messages[below(random, std::size(messages))]);
            app->send(below(random, 3) ? bytes : damaged(bytes, random));
            if (room.white.participant->isPlaying() && room.white.game().mainLine().size() % 2 == 1) {
                const std::vector<core::Move> own = lastPosition(room.white.game()).legalMoves();
                if (!own.empty())
                    room.white.participant->move(own[below(random, own.size())]);
            }
            room.white.participant->agreeToRematch();
            room.time.advance(milliseconds(below(random, 3'000)));
        }
        // Whatever the other one sends, an honest player is not affected.
        QCOMPARE(room.white.state(), Participant::State::Joined);
        games += room.white.participant->game() != nullptr;
        room.white.participant->resign();
        room.settle();
        QVERIFY(!room.white.participant->isPlaying());
    }
    QVERIFY(games > 80);
}

void TestRandom::nonsenseToTheParticipant()
{
    std::mt19937 random(12);
    int closed = 0;
    for (int round = 0; round < 400; ++round) {
        SimulatedTime time;
        const QByteArray token = createSecret();
        std::shared_ptr<MemoryLine> line;
        std::unique_ptr<Connection> host;
        Participant participant(
            [&] {
                line = std::make_shared<MemoryLine>(time);
                std::unique_ptr<Connection> end = line->createEnd(0);
                line->open(0, [&] {
                    host = line->createEnd(1);
                    host->send(writeHostMessage(Greeting{}));
                    host->send(writeHostMessage(Joined{token, 0}));
                });
                return end;
            },
            Access{createSecret()}, [] { return AppStatus{true}; }, time);
        participant.join("Anna");
        time.advance({});
        for (int i = 0; i < 40 && participant.state() != Participant::State::Closed; ++i) {
            const int moves = participant.game() ? movesPlayed(participant.game()->confirmedGame()) : 0;
            GameState game{1, 1, moves};
            game.names = {"Host", "Anna"};
            const core::Position position
                = participant.game() ? lastPosition(participant.game()->confirmedGame()) : core::Position();
            const std::vector<core::Move> legal = position.legalMoves();
            if (position.sideToMove() == core::Color::White && !legal.empty())
                game.moves = {core::writeUci(legal[below(random, legal.size())])};
            else if (!legal.empty() && participant.move(legal[below(random, legal.size())]))
                game.moves = {participant.game()->unconfirmedMove()->uci};
            if (below(random, 100) == 0)
                game.end = GameEnd{static_cast<EndReason>(below(random, 12)), core::Color::White};
            const RoomState state{{PlayerState{"Anna"}, PlayerState{"Host"}}, game};
            const HostMessage others[] = {
                Alive{}, CheckQuestion{token}, FairPlayReport{}, Greeting{}, Joined{token, 0},
                MoveRejected{moves}, Refused{Refusal::RoomClosed}, RoomState{},
            };
            const bool isState = below(random, 50) != 0;
            const QByteArray bytes
                = writeHostMessage(isState ? HostMessage(state) : others[below(random, std::size(others))]);
            if (host)
                host->send(below(random, 60) ? bytes : damaged(bytes, random));
            time.advance(milliseconds(below(random, 3'000)));
        }
        const bool isClosed = participant.state() == Participant::State::Closed;
        closed += isClosed;
        QCOMPARE(isClosed, participant.access().token.isEmpty());
        QVERIFY(!isClosed || (participant.problem() && !participant.isPlaying()));
    }
    QVERIFY2(closed > 100 && closed < 390, qPrintable(QString::number(closed)));
}

void TestRandom::games_data()
{
    QTest::addColumn<int>("failures"); // in 100 moves
    QTest::newRow("calm") << 0;
    QTest::newRow("stormy") << 15;
}

// Both apps play random moves until the end. Afterwards both know exactly the same.
void TestRandom::games()
{
    QFETCH(int, failures);
    std::mt19937 random(13);
    QSet<int> reasons;
    for (int round = 0; round < 40; ++round) {
        TestRoom room(round % 3 ? std::optional(TimeControl{5min, 1s}) : std::nullopt);
        room.white.delay = milliseconds(below(random, 300));
        room.black.delay = milliseconds(below(random, 300));
        room.begin();
        while (room.white.participant->isPlaying() || room.black.participant->isPlaying()) {
            for (Player *player : {&room.white, &room.black}) {
                if (below(random, 100) < static_cast<std::size_t>(failures)) {
                    if (below(random, 2)) {
                        player->line->cut();
                    } else if (below(random, 2)) {
                        player->line->freeze();
                        room.time.advance(milliseconds(below(random, 20'000)));
                        player->line->thaw();
                    } else if (player->participant->isPlaying()) {
                        player->start();
                    }
                }
                if (!player->participant->isPlaying() || !player->participant->game())
                    continue;
                const std::vector<core::Move> moves = lastPosition(player->game()).legalMoves();
                if (!moves.empty())
                    player->participant->move(moves[below(random, moves.size())]);
                if (below(random, 400) == 0)
                    player->participant->resign();
                if (below(random, 60) == 0)
                    player->participant->agreeToDraw();
                if (below(random, 10) == 0)
                    player->participant->claimDraw();
            }
            room.time.advance(milliseconds(below(random, 3'000)));
        }
        room.time.advance(10s);
        for (const Player *player : {&room.white, &room.black}) {
            QCOMPARE(player->state(), Participant::State::Joined);
            QVERIFY(player->end().has_value());
            QVERIFY(!hasHints(player->participant->fairPlayReport()->players[0]));
            QVERIFY(!hasHints(player->participant->fairPlayReport()->players[1]));
        }
        QCOMPARE(room.white.end(), room.black.end());
        QCOMPARE(differenceBetween(room.white.game(), room.black.game()), QString());
        QCOMPARE(room.white.participant->clock(), room.black.participant->clock());
        QCOMPARE(room.white.participant->fairPlayReport(), room.black.participant->fairPlayReport());
        reasons.insert(static_cast<int>(room.white.end()->reason));
    }
    QVERIFY(reasons.size() >= 3);
}

QTEST_GUILESS_MAIN(TestRandom)
#include "tst_random.moc"
