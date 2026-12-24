// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/protocol/json_format.h"

#include <QTest>

using namespace room;
using namespace std::chrono_literals;
using core::Color;

namespace {

const QByteArray kSecret(32, 'a');
const QByteArray kToken(32, 'b');

} // namespace

class TestJsonFormat : public QObject
{
    Q_OBJECT

private slots:
    void keepsPlayerMessages();
    void keepsHostMessages();
    void refusesPlayerMessages_data();
    void refusesPlayerMessages();
    void refusesHostMessages_data();
    void refusesHostMessages();
    void brokenChecksAreNoReasonToStop();
    void understandsOtherVersions();
    void limitsSize();
    void longestGameFits();
};

// Whatever is written can be read again, and gives the same text.
void TestJsonFormat::keepsPlayerMessages()
{
    CheckAnswer answer{kSecret, 3, "digest", ClockTimes{1s, 2ms}, false, 4, 5s};
    const PlayerMessage messages[] = {
        Alive{}, answer, CheckAnswer{kSecret}, Join{kSecret, QString::fromUtf8("Jürgen \"♞\"")},
        Join{kSecret, "", kToken}, MakeMove{12, "e7e8q"}, Resign{}, AgreeToDraw{}, DeclineDraw{}, ClaimDraw{},
        AgreeToRematch{}, Leave{},
    };
    for (const PlayerMessage &message : messages) {
        const QByteArray bytes = writePlayerMessage(message);
        const std::optional<PlayerMessage> read = readPlayerMessage(bytes);
        QVERIFY2(read.has_value(), bytes);
        QCOMPARE(read->index(), message.index());
        QCOMPARE(writePlayerMessage(*read), bytes);
    }
    const auto join = std::get<Join>(*readPlayerMessage(writePlayerMessage(messages[3])));
    QCOMPARE(join.name, QString::fromUtf8("Jürgen \"♞\""));
    QCOMPARE(join.secret, kSecret);
}

void TestJsonFormat::keepsHostMessages()
{
    GameState clocked{2, 1, 3, {"e2e4", "e7e5"}, {1s, 2s}, ClockTimes{3s, 4s}, Color::Black};
    clocked.names = {"Anna", "Ben"};
    RoomState running{{PlayerState{"Anna"}, PlayerState{"Ben", 5s, true}}, clocked};
    RoomState ended{{PlayerState{"Anna"}, std::nullopt}, GameState{}};
    ended.game->names = clocked.names;
    ended.game->end = GameEnd{EndReason::Resignation, Color::White};
    FairPlayReport report;
    report.players[1] = {1, 2, 3, 4, 5, 6, 7, 8, 9s};
    std::vector<HostMessage> messages = {
        Alive{}, CheckQuestion{kSecret}, report, Greeting{}, Greeting{kProtocolVersion, TimeControl{3min, 2s}, true},
        Joined{kToken, 1}, RoomState{}, running, ended, MoveRejected{7},
    };
    for (const Refusal reason :
         {Refusal::WrongSecret, Refusal::TooManyAttempts, Refusal::RoomFull, Refusal::InvalidName, Refusal::SeatLost,
          Refusal::Replaced, Refusal::InvalidMessage, Refusal::RoomClosed})
        messages.push_back(Refused{reason});
    for (const EndReason reason :
         {EndReason::Checkmate, EndReason::Stalemate, EndReason::InsufficientMaterial, EndReason::SeventyFiveMoves,
          EndReason::FivefoldRepetition, EndReason::FiftyMoves, EndReason::ThreefoldRepetition,
          EndReason::DrawAgreement, EndReason::Resignation, EndReason::Time, EndReason::Abandoned,
          EndReason::Aborted}) {
        ended.game->end = GameEnd{reason};
        messages.push_back(ended);
    }
    for (const HostMessage &message : messages) {
        const QByteArray bytes = writeHostMessage(message);
        const std::optional<HostMessage> read = readHostMessage(bytes);
        QVERIFY2(read.has_value(), bytes);
        QCOMPARE(read->index(), message.index());
        QCOMPARE(writeHostMessage(*read), bytes);
    }
    QCOMPARE(std::get<FairPlayReport>(*readHostMessage(writeHostMessage(report))), report);
}

void TestJsonFormat::refusesPlayerMessages_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("no JSON") << QByteArray("hello");
    QTest::newRow("binary") << QByteArray("\x00\xff\x12", 3);
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("no type") << QByteArray("{}");
    QTest::newRow("type is a number") << QByteArray(R"({"type":1})");
    QTest::newRow("unknown type") << QByteArray(R"({"type":"cheat"})");
    QTest::newRow("message of the host") << QByteArray(R"({"type":"moveRejected","number":1})");
    QTest::newRow("unknown field") << QByteArray(R"({"type":"resign","really":true})");
    QTest::newRow("missing field") << QByteArray(R"({"type":"move","number":1})");
    QTest::newRow("negative number") << QByteArray(R"({"type":"move","number":-1,"uci":"e2e4"})");
    QTest::newRow("fraction") << QByteArray(R"({"type":"move","number":1.5,"uci":"e2e4"})");
    QTest::newRow("huge number") << QByteArray(R"({"type":"move","number":1e300,"uci":"e2e4"})");
    QTest::newRow("number as text") << QByteArray(R"({"type":"move","number":"1","uci":"e2e4"})");
    QTest::newRow("short secret") << QByteArray(R"({"type":"join","name":"Anna","secret":"aa"})");
    QTest::newRow("empty token")
        << "{\"type\":\"join\",\"name\":\"Anna\",\"token\":\"\",\"secret\":\"" + kSecret + "\"}";
}

void TestJsonFormat::refusesPlayerMessages()
{
    QFETCH(QByteArray, bytes);
    QVERIFY(!readPlayerMessage(bytes));
}

void TestJsonFormat::refusesHostMessages_data()
{
    QTest::addColumn<QByteArray>("bytes");
    const auto state = [](const char *game) {
        QByteArray named(game);
        if (named.endsWith('}'))
            named.insert(named.size() - 1, R"(,"names":["Anna","Ben"])");
        return R"({"type":"state","players":[null,null],"game":)" + named + "}";
    };
    QTest::newRow("message of a player") << QByteArray(R"({"type":"resign"})");
    QTest::newRow("one player") << QByteArray(R"({"type":"state","players":[null]})");
    QTest::newRow("invisible name")
        << QByteArray("{\"type\":\"state\",\"players\":[null,{\"name\":\"\\u202e\",\"rematch\":false}]}");
    QTest::newRow("huge number of the game") << state(R"({"number":2147483647,"white":0,"from":0,"moves":[]})");
    QTest::newRow("huge number of the first move") << state(R"({"number":1,"white":0,"from":2147483647,"moves":[]})");
    QTest::newRow("no names")
        << QByteArray(R"({"type":"state","players":[null,null],"game":{"number":1,"white":0,"from":0,"moves":[]}})");
    QTest::newRow("game is null") << state("null");
    QTest::newRow("no moves") << state(R"({"number":1,"white":0,"from":0})");
    QTest::newRow("third seat") << state(R"({"number":1,"white":2,"from":0,"moves":[]})");
    QTest::newRow("half a clock") << state(R"({"number":1,"white":0,"from":0,"moves":[],"left":[],"clock":[1]})");
    QTest::newRow("negative time")
        << state(R"({"number":1,"white":0,"from":0,"moves":[],"left":[],"clock":[1,-1]})");
    QTest::newRow("time without move")
        << state(R"({"number":1,"white":0,"from":0,"moves":[],"left":[5],"clock":[1,1]})");
    QTest::newRow("times without clock") << state(R"({"number":1,"white":0,"from":0,"moves":[],"left":[]})");
    QTest::newRow("unknown end")
        << state(R"({"number":1,"white":0,"from":0,"moves":[],"end":{"reason":"boredom"}})");
    QTest::newRow("unknown color")
        << state(R"({"number":1,"white":0,"from":0,"moves":[],"drawOffer":"green"})");
    QTest::newRow("unknown refusal") << QByteArray(R"({"type":"refused","reason":"mood"})");
    QTest::newRow("impossible time control")
        << QByteArray(R"({"type":"greeting","version":1,"checks":true,"timeControl":{"initial":0,"increment":0}})");
    QTest::newRow("incomplete greeting") << QByteArray(R"({"type":"greeting","version":1})");
    QTest::newRow("incomplete report") << QByteArray(R"({"type":"report","white":{},"black":{}})");
}

void TestJsonFormat::refusesHostMessages()
{
    // The base of the wrong ones is right.
    QVERIFY(readHostMessage(R"({"type":"state","players":[null,null],"game":{"number":1000000,"white":0,"from":0,)"
                            R"("moves":[],"names":["Anna","Ben"]}})"));
    QFETCH(QByteArray, bytes);
    QVERIFY(!readHostMessage(bytes));
}

void TestJsonFormat::brokenChecksAreNoReasonToStop()
{
    const auto answer = readPlayerMessage(R"({"type":"answer","moves":-5,"unknown":1})");
    QVERIFY(answer && std::get<CheckAnswer>(*answer).nonce.isEmpty());
    const auto question = readHostMessage(R"({"type":"question"})");
    QVERIFY(question && std::get<CheckQuestion>(*question).nonce.isEmpty());
}

void TestJsonFormat::understandsOtherVersions()
{
    const auto newer = readHostMessage(R"({"type":"greeting","version":7,"mode":{"chat":true}})");
    QVERIFY(newer.has_value());
    QCOMPARE(std::get<Greeting>(*newer), Greeting{7});
}

void TestJsonFormat::limitsSize()
{
    const QByteArray move = writePlayerMessage(MakeMove{1, "e2e4"});
    QVERIFY(readPlayerMessage(move + QByteArray(kLargestPlayerMessage - move.size(), ' ')));
    QVERIFY(!readPlayerMessage(move + QByteArray(kLargestPlayerMessage - move.size() + 1, ' ')));
    const QByteArray alive = writeHostMessage(Alive{});
    QVERIFY(!readHostMessage(alive + QByteArray(kLargestHostMessage, ' ')));
    // The longest name
    const Join join{kSecret, QString::fromUtf8("🐴").repeated(20), kToken};
    QVERIFY(readPlayerMessage(writePlayerMessage(join)));
    QVERIFY(!readPlayerMessage(QByteArray(1000, '[')));
    QVERIFY(!readHostMessage(QByteArray(100'000, '[')));
}

void TestJsonFormat::longestGameFits()
{
    GameState game;
    game.names = {"Anna", "Ben"};
    game.moves.assign(18'000, "a7b8q");
    game.left.assign(18'000, 1'000'000'000ms);
    game.clock = ClockTimes{1'000'000'000ms, 1'000'000'000ms};
    const RoomState state{{PlayerState{"Anna"}, PlayerState{"Ben"}}, game};
    const QByteArray bytes = writeHostMessage(state);
    QVERIFY(bytes.size() < kLargestHostMessage);
    QVERIFY(readHostMessage(bytes));
}

QTEST_APPLESS_MAIN(TestJsonFormat)
#include "tst_json_format.moc"
