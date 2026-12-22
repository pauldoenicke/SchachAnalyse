// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/archive_parser.h"
#include "sources/chesscom/game_info_parser.h"
#include "tests/sources/fake_archive.h"

#include <QTest>

namespace {

std::optional<GameSummary> parseSingle(const FakeGame &game, const QString &player = "testplayer")
{
    const std::optional<MonthGames> month = parseMonth(FakeArchive::monthJson({game}), player);
    return month && month->games.size() == 1 ? std::optional(month->games.first().summary) : std::nullopt;
}

} // namespace

class TestArchiveParser : public QObject
{
    Q_OBJECT

private slots:
    void readsArchiveList();
    void rejectsDamagedAnswers_data();
    void rejectsDamagedAnswers();
    void readsGame();
    void readsOutcome_data();
    void readsOutcome();
    void readsTimeControl_data();
    void readsTimeControl();
    void readsAccuracy();
    void marksVariants();
    void skipsUnusableGames();
    void sortsByEnd();
    void readsGameInfo();
};

void TestArchiveParser::readsArchiveList()
{
    const auto list = parseArchiveList(R"({"archives":["https://api.chess.com/pub/player/renamed/games/2019/12",
        "https://api.chess.com/pub/player/renamed/games/2020/01"]})", "testplayer");
    QVERIFY(list);
    QCOMPARE(list->player, "renamed");
    QCOMPARE(list->months, (QList<ArchiveMonth>{{2020, 1}, {2019, 12}}));

    const auto empty = parseArchiveList(R"({"archives":[]})", "testplayer");
    QVERIFY(empty);
    QCOMPARE(empty->player, "testplayer");
    QVERIFY(empty->months.isEmpty());
}

void TestArchiveParser::rejectsDamagedAnswers_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("HTML") << QByteArray("<html>Maintenance</html>");
    QTest::newRow("cut off") << QByteArray(R"({"archives":["https://api.chess.com/pub/player/a/games/2020/01")");
    QTest::newRow("array") << QByteArray("[]");
    QTest::newRow("wrong type") << QByteArray(R"({"archives":1,"games":{},"status":2,"game":[]})");
    QTest::newRow("month 13") << QByteArray(R"({"archives":["https://api.chess.com/pub/player/abc/games/2020/13"]})");
    QTest::newRow("wrong player") << QByteArray(R"({"archives":["https://api.chess.com/pub/player/a%2Fb/games/2020/01"]})");
}

void TestArchiveParser::rejectsDamagedAnswers()
{
    QFETCH(QByteArray, json);
    QVERIFY(!parseArchiveList(json, "testplayer"));
    QVERIFY(!parseMonth(json, "testplayer"));
    QVERIFY(!parseIsClosed(json));
    QVERIFY(!parseGameInfo(json));
}

void TestArchiveParser::readsGame()
{
    const std::optional<GameSummary> game = parseSingle({});
    QVERIFY(game);
    QCOMPARE(game->color, GameSummary::White);
    QCOMPARE(game->player().name, "TestPlayer");
    QCOMPARE(game->opponent().name, "Opponent_1");
    QCOMPARE(game->opponent().rating, 1400);
    QCOMPARE(game->timeClass, GameSummary::Blitz);
    QCOMPARE(game->endTime, FakeGame().end);
    QCOMPARE(game->link(), QUrl("https://www.chess.com/game/live/1000"));
    QCOMPARE(game->id, 1000);
    QCOMPARE(game->uuid, QUuid::fromString(FakeGame().uuid()));
    QVERIFY(game->rated);
    QVERIFY(game->isStandardChess());
    QVERIFY(!game->player().accuracy);

    QCOMPARE(parseSingle({}, "opponent_1")->color, GameSummary::Black);
}

void TestArchiveParser::readsOutcome_data()
{
    QTest::addColumn<QString>("white");
    QTest::addColumn<QString>("black");
    QTest::addColumn<int>("outcome");
    QTest::addColumn<int>("reason");
    const auto add = [](const char *white, const char *black, GameSummary::Outcome outcome, GameSummary::Reason reason) {
        QTest::addRow("%s %s", white, black) << white << black << int(outcome) << int(reason);
    };
    add("win", "checkmated", GameSummary::Win, GameSummary::Checkmate);
    add("win", "timeout", GameSummary::Win, GameSummary::Timeout);
    add("win", "threecheck", GameSummary::Win, GameSummary::VariantRule);
    add("win", "something new", GameSummary::Win, GameSummary::UnknownReason);
    add("aborted", "aborted", GameSummary::Aborted, GameSummary::UnknownReason);
    add("resigned", "win", GameSummary::Loss, GameSummary::Resignation);
    add("abandoned", "win", GameSummary::Loss, GameSummary::Abandonment);
    add("agreed", "agreed", GameSummary::Draw, GameSummary::Agreement);
    add("repetition", "repetition", GameSummary::Draw, GameSummary::Repetition);
    add("stalemate", "stalemate", GameSummary::Draw, GameSummary::Stalemate);
    add("insufficient", "insufficient", GameSummary::Draw, GameSummary::InsufficientMaterial);
    add("50move", "50move", GameSummary::Draw, GameSummary::FiftyMoves);
    add("timevsinsufficient", "timevsinsufficient", GameSummary::Draw, GameSummary::TimeoutVsInsufficientMaterial);
}

void TestArchiveParser::readsOutcome()
{
    QFETCH(QString, white);
    QFETCH(QString, black);
    const std::optional<GameSummary> game = parseSingle({.whiteResult = white, .blackResult = black});
    QVERIFY(game);
    QTEST(int(game->outcome), "outcome");
    QTEST(int(game->reason), "reason");
}

void TestArchiveParser::readsTimeControl_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("expected");
    QTest::newRow("base") << "180" << QList{180, 0, 0};
    QTest::newRow("increment") << "900+10" << QList{900, 10, 0};
    QTest::newRow("daily") << "1/259200" << QList{0, 0, 259200};
    QTest::newRow("unknown") << "40/9000:3600" << QList{0, 0, 0};
}

void TestArchiveParser::readsTimeControl()
{
    QFETCH(QString, text);
    const std::optional<GameSummary> game = parseSingle({.timeControl = text});
    QVERIFY(game);
    const GameSummary::TimeControl control = game->timeControl;
    QTEST((QList{control.baseSeconds, control.incrementSeconds, control.secondsPerMove}), "expected");
}

void TestArchiveParser::readsAccuracy()
{
    QJsonObject json = FakeGame().json();
    json["accuracies"] = QJsonObject{{"white", 91.5}, {"black", 400}};
    const QByteArray month = QJsonDocument(QJsonObject{{"games", QJsonArray{json}}}).toJson();
    const GameSummary game = parseMonth(month, "testplayer")->games.first().summary;
    QCOMPARE(game.player().accuracy, 91.5);
    QVERIFY(!game.opponent().accuracy); // impossible value
}

void TestArchiveParser::marksVariants()
{
    QCOMPARE(parseSingle({.rules = "chess960"})->variant, "chess960");

    QJsonObject json = FakeGame().json();
    json.remove("rules");
    const QByteArray month = QJsonDocument(QJsonObject{{"games", QJsonArray{json}}}).toJson();
    QVERIFY(!parseMonth(month, "testplayer")->games.first().summary.isStandardChess());
}

void TestArchiveParser::skipsUnusableGames()
{
    QJsonArray games{FakeGame().json(), 5, QJsonObject()};
    const auto addWith = [&games](const QString &key, const QJsonValue &value) {
        QJsonObject game = FakeGame().json();
        game[key] = value;
        games.append(game);
    };
    addWith("url", "https://example.org/game/live/1");
    addWith("url", "javascript:alert(1)");
    addWith("end_time", "yesterday");
    addWith("white", QJsonObject{{"username", "<b>Name</b>"}, {"result", "win"}});
    addWith("white", QJsonObject{{"username", "Somebody"}, {"result", "win"}}); // not a game of this player
    addWith("black", QJsonObject{{"username", "Opponent_1"}, {"result", "win"}}); // Both would have won.
    addWith("white", QJsonObject{{"username", "TestPlayer"}, {"result", "resigned"}}); // Both would have lost.
    const auto month = parseMonth(QJsonDocument(QJsonObject{{"games", games}}).toJson(), "testplayer");
    QVERIFY(month);
    QCOMPARE(month->games.size(), 1);
    QCOMPARE(month->unreadable, 9);
}

void TestArchiveParser::sortsByEnd()
{
    const QDateTime end = FakeGame().end;
    const auto month = parseMonth(FakeArchive::monthJson({{.id = 1, .end = end}, {.id = 3, .end = end.addDays(2)},
                                                          {.id = 2, .end = end.addDays(1)}}), "testplayer");
    QList<qint64> ids;
    for (const ArchivedGame &game : month->games)
        ids.append(game.summary.id);
    QCOMPARE(ids, (QList<qint64>{3, 2, 1}));
}

void TestArchiveParser::readsGameInfo()
{
    const auto info = parseGameInfo(R"({"game":{"id":1000,"isFinished":true,"type":"chess","endTime":1589112000,
        "pgnHeaders":{"White":"TestPlayer","Black":"Opponent_1"}}})");
    QVERIFY(info);
    QVERIFY(info->finished);
    QVERIFY(info->variant.isEmpty());
    QCOMPARE(info->white, "TestPlayer");
    QCOMPARE(info->endTime, FakeGame().end);

    const auto running = parseGameInfo(R"({"game":{"id":1000,"isFinished":false}})");
    QVERIFY(running);
    QVERIFY(!running->finished);
    // Without this field nobody knows whether the game is over.
    QVERIFY(!parseGameInfo(R"({"game":{"type":"chess","endTime":1589112000,"pgnHeaders":{"White":"TestPlayer"}}})"));
}

QTEST_GUILESS_MAIN(TestArchiveParser)
#include "tst_archive_parser.moc"
