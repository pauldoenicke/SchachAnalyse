// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/game_source.h"
#include "tests/sources/fake_archive.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace std::chrono_literals;
using Code = SourceError::Code;
using State = GameSource::State;

namespace {

const QString gameLink = "https://www.chess.com/game/live/%1";

QJsonObject infoFor(const FakeGame &game)
{
    return {{"id", game.id}, {"uuid", game.uuid()}, {"isFinished", true}, {"type", "chess"},
            {"endTime", game.end.toSecsSinceEpoch()},
            {"pgnHeaders", QJsonObject{{"White", game.white}, {"Black", game.black}}}};
}

} // namespace

class TestGameSource : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void opensText();
    void reportsUselessInput();
    void startsSearch();
    void opensSearchResult();
    void opensSearchResultOffline();
    void opensAbortedGame();
    void refusesUselessSearchResults();
    void findsLinkedGame_data();
    void findsLinkedGame();
    void findsGameAtTheEndOfTheMonth();
    void findsGameInNeighboringMonth();
    void refusesRunningGame();
    void neverReusesGameInfo();
    void refusesVariant();
    void reportsMissingGame();
    void reportsGameThatIsNotArchivedYet();
    void asksForUsername_data();
    void asksForUsername();
    void usesNameInLinkWithoutGameInfo();
    void asksForUsernameInTheBrowser();
    void findsGameByUsername_data();
    void findsGameByUsername();
    void findsDailyGameInAnyMonth();
    void findsOldGameWithFewRequests();
    void doesNotFindGameOfOthers();
    void reportsMissingConnection();
    void replacesPreviousCall();
    void cancels();

private:
    void create(bool canIdentifyGames = true);
    // Waits until something has happened and returns the error, if any.
    std::optional<Code> open(const QString &text);
    std::optional<Code> openRow(int row);
    std::optional<Code> wait();
    void search();

    FakeArchive m_archive;
    QTemporaryDir m_folder;
    std::unique_ptr<TestServer> m_server;
    std::unique_ptr<GameSource> m_source;
    QList<LoadResult> m_loaded;
    QList<SourceError> m_errors;
};

void TestGameSource::init()
{
    m_archive = {};
    m_server = std::make_unique<TestServer>([this](const TestRequest &request) { return m_archive(request); });
    create();
}

void TestGameSource::create(bool canIdentifyGames)
{
    GameSourceSettings settings;
    settings.servers = {m_server->url(), m_server->url()};
    settings.http.retryDelay = 1ms;
    settings.http.cacheFolder = QTemporaryDir(m_folder.path() + "/XXXXXX").path();
    settings.canIdentifyGames = canIdentifyGames;
    m_source = std::make_unique<GameSource>(settings);
    m_loaded.clear();
    m_errors.clear();
    connect(m_source.get(), &GameSource::loaded, this, [this](const LoadResult &result) { m_loaded.append(result); });
    connect(m_source.get(), &GameSource::failed, this, [this](const SourceError &error) { m_errors.append(error); });
}

std::optional<Code> TestGameSource::open(const QString &text)
{
    m_loaded.clear();
    m_errors.clear();
    m_source->open(text);
    return wait();
}

std::optional<Code> TestGameSource::wait()
{
    if (!QTest::qWaitFor([this] { return m_source->state() != State::Loading; }, 10s))
        qFatal("No result");
    return m_errors.isEmpty() ? std::nullopt : std::optional(m_errors.first().code);
}

void TestGameSource::opensText()
{
    QCOMPARE(open("1. e4 e5 1-0"), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    QCOMPARE(open("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    // Copied from websites and files
    QCOMPARE(open(QString::fromUtf8("\uFEFF4k3/8/8/8/8/8/4P3/4K3 w - - 0 1")), std::nullopt);
    QCOMPARE(open(QString::fromUtf8("4k3/8/8/8/8/8/4P3/4K3\u00A0w\u00A0-\u202F-\u00A00 1")), std::nullopt);
    QCOMPARE(open(QString::fromUtf8("\uFEFF1.\u00A0e4\u00A0e5 1-0")), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    QVERIFY(m_server->requests.isEmpty());
}

void TestGameSource::reportsUselessInput()
{
    QCOMPARE(open(" "), Code::EmptyInput);
    QCOMPARE(open("what is this?"), Code::UnknownInput);
    QCOMPARE(open("https://lichess.org/abcdefgh"), Code::UnsupportedLink);
    QCOMPARE(open("1. e4 Ke7"), Code::InvalidPgn);
    QCOMPARE(open("8/8/8/8/8/8/8/8 w - - 0 1"), Code::InvalidFen);
    QCOMPARE(open("[Site \"Chess.com\"]\n\n1. e4 e5 *"), Code::GameNotFinished);
    QVERIFY(m_loaded.isEmpty());
}

void TestGameSource::startsSearch()
{
    m_archive.add({});
    const QSignalSpy started(m_source.get(), &GameSource::searchStarted);
    QCOMPARE(open("TestPlayer"), std::nullopt);
    QCOMPARE(started.size(), 1);
    QTRY_COMPARE(m_source->search()->rowCount(), 1);
}

void TestGameSource::search()
{
    m_source->search()->search("testplayer");
    QTRY_COMPARE(m_source->search()->state(), GameSearch::State::Complete);
}

std::optional<Code> TestGameSource::openRow(int row)
{
    m_loaded.clear();
    m_errors.clear();
    m_source->openSearchResult(row);
    return wait();
}

void TestGameSource::opensSearchResult()
{
    m_archive.add({.id = 1000, .black = "Opponent_1", .timeClass = "daily"}); // Daily games have their own numbers.
    m_archive.add({.id = 1000, .black = "Opponent_2", .end = FakeGame().end.addDays(-1)});
    search();
    m_server->requests.clear();
    QCOMPARE(openRow(1), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    const LoadedGame &loaded = m_loaded.first().games.first();
    QCOMPARE(loaded.game.header("Black"), std::string_view("Opponent_2"));
    QCOMPARE(loaded.game.mainLine().size(), std::size_t(4));
    QVERIFY(loaded.game.isFinished());
    QCOMPARE(loaded.summary->opponent().name, "Opponent_2");
    // The month is still in the cache.
    QVERIFY(m_server->requests.isEmpty());
}

void TestGameSource::opensSearchResultOffline()
{
    m_archive.add({.end = QDateTime::currentDateTimeUtc()}); // The current month has to be confirmed.
    search();
    m_server->stop();
    QCOMPARE(openRow(0), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
}

void TestGameSource::opensAbortedGame()
{
    m_archive.add({.whiteResult = "aborted", .blackResult = "aborted", .pgn = "[Site \"Chess.com\"]\n[Result \"*\"]\n\n1. e4 e5 *"});
    search();
    QCOMPARE(m_source->search()->index(0).data(GameSearch::OutcomeRole), int(GameSummary::Aborted));
    QCOMPARE(openRow(0), std::nullopt);
    // Therefore without the coach.
    QVERIFY(!m_loaded.first().games.first().game.isFinished());
}

void TestGameSource::refusesUselessSearchResults()
{
    m_archive.add({.id = 1, .end = FakeGame().end.addDays(-1), .rules = "crazyhouse"});
    m_archive.add({.id = 2, .end = FakeGame().end.addDays(-2), .pgn = "1. e4 Ke7 1-0"});
    m_archive.add({.id = 3, .end = FakeGame().end.addDays(-3), .pgn = "1. e4 e5 *"});
    m_archive.add({.id = 4, .end = FakeGame().end.addDays(-4), .pgn = "[Variant \"Chess960\"]\n\n1. e4 e5 1-0"});
    m_archive.add({.id = 5, .end = FakeGame().end.addDays(-5), .pgn = " "});
    search();
    QCOMPARE(m_source->search()->rowCount(), 5); // All of them stay visible.
    QCOMPARE(m_source->search()->index(0).data(GameSearch::VariantRole), "crazyhouse");
    const QList<Code> expected{Code::UnsupportedVariant, Code::InvalidPgn, Code::GameNotFinished, Code::InvalidPgn, Code::InvalidPgn};
    for (int row = 0; row < 5; ++row) {
        QCOMPARE(openRow(row), expected[row]);
        QVERIFY(m_loaded.isEmpty());
    }
}

void TestGameSource::findsLinkedGame_data()
{
    QTest::addColumn<QString>("id");
    QTest::newRow("number") << "1000";
    QTest::newRow("UUID") << FakeGame().uuid();
}

void TestGameSource::findsLinkedGame()
{
    QFETCH(QString, id);
    m_archive.add({.id = 999});
    m_archive.add({.id = 1000, .timeClass = "daily"}); // Daily games have their own numbers.
    m_archive.months["2020/05"].last().pgn = "1. d4 d5 0-1";
    if (id != "1000")
        m_archive.months["2020/05"].removeLast(); // Otherwise the UUID would exist twice.
    m_archive.add({});
    m_archive.liveInfo[id] = infoFor({});
    QCOMPARE(open(gameLink.arg(id)), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    QCOMPARE(m_loaded.first().games.first().summary->id, 1000);
    QCOMPARE(m_loaded.first().games.first().game.mainLine().size(), std::size_t(4));
    QCOMPARE(m_server->requests.size(), 2);
}

void TestGameSource::findsGameAtTheEndOfTheMonth()
{
    // Chess.com uses Pacific time, where it is still May.
    const FakeGame game{.white = "Unknown_1", .black = "TestPlayer",
                        .end = QDateTime(QDate(2020, 6, 1), QTime(5, 0), QTimeZone::UTC)};
    m_archive.months["2020/05"] = {game};
    m_archive.liveInfo["1000"] = infoFor(game);
    QCOMPARE(open(gameLink.arg(1000)), std::nullopt);
    // The archive of White does not exist, that of Black contains the game.
    QCOMPARE(m_server->paths().mid(1), (QStringList{"/pub/player/unknown_1/games/2020/05", "/pub/player/testplayer/games/2020/05"}));
}

void TestGameSource::findsGameInNeighboringMonth()
{
    // Daylight saving time: In California it is already June, although eight hours less would be May.
    const FakeGame game{.end = QDateTime(QDate(2020, 6, 1), QTime(7, 30), QTimeZone::UTC)};
    m_archive.months["2020/05"] = {};
    m_archive.months["2020/06"] = {game};
    m_archive.liveInfo["1000"] = infoFor(game);
    QCOMPARE(open(gameLink.arg(1000)), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
}

void TestGameSource::refusesRunningGame()
{
    m_archive.add({});
    m_archive.liveInfo["1000"] = infoFor({});
    m_archive.liveInfo["1000"]["isFinished"] = false;
    QCOMPARE(open(gameLink.arg(1000)), Code::GameNotFinished);
    QCOMPARE(m_server->requests.size(), 1);
}

void TestGameSource::neverReusesGameInfo()
{
    m_archive.add({});
    m_archive.liveInfo["1000"] = infoFor({});
    QCOMPARE(open(gameLink.arg(1000)), std::nullopt);
    m_archive.liveInfo["1000"]["isFinished"] = false;
    QCOMPARE(open(gameLink.arg(1000)), Code::GameNotFinished);
    m_archive.special["/callback/live/game/1000"] = {500};
    open(gameLink.arg(1000));
    QCOMPARE(m_source->state(), State::WaitingForUsername);
}

void TestGameSource::refusesVariant()
{
    m_archive.liveInfo["1000"] = infoFor({});
    m_archive.liveInfo["1000"]["type"] = "chess960";
    QCOMPARE(open(gameLink.arg(1000)), Code::UnsupportedVariant);
}

void TestGameSource::reportsMissingGame()
{
    QCOMPARE(open(gameLink.arg(1000)), Code::GameNotFound);
}

void TestGameSource::reportsGameThatIsNotArchivedYet()
{
    m_archive.liveInfo["1000"] = infoFor({.end = QDateTime::currentDateTimeUtc().addSecs(-60)});
    QCOMPARE(open(gameLink.arg(1000)), Code::GameNotArchivedYet);
    m_archive.liveInfo["1000"] = infoFor({});
    QCOMPARE(open(gameLink.arg(1000)), Code::GameNotFound);
}

void TestGameSource::asksForUsername_data()
{
    QTest::addColumn<TestResponse>("response");
    QTest::newRow("refused") << TestResponse{403, "<html>"};
    QTest::newRow("address is gone") << TestResponse{404, "<html>"};
    QTest::newRow("failure") << TestResponse{500};
    QTest::newRow("other format") << TestResponse{200, "{}"};
}

void TestGameSource::asksForUsername()
{
    QFETCH(TestResponse, response);
    m_archive.add({});
    m_archive.special["/callback/live/game/1000"] = response;
    QCOMPARE(open(gameLink.arg(1000)), std::nullopt);
    QCOMPARE(m_source->state(), State::WaitingForUsername);
    QVERIFY(m_loaded.isEmpty());

    m_source->openWithUsername("a/b");
    QCOMPARE(m_errors.last().code, Code::InvalidUsername);
    QCOMPARE(m_source->state(), State::WaitingForUsername);
    m_errors.clear();
    m_source->openWithUsername(" TestPlayer ");
    QCOMPARE(wait(), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
}

void TestGameSource::usesNameInLinkWithoutGameInfo()
{
    m_archive.add({});
    m_archive.special["/callback/live/game/1000"] = {403, "<html>"};
    QCOMPARE(open(gameLink.arg(1000) + "?username=testplayer"), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);

    // The name in the gameLink can be wrong.
    for (const bool canIdentifyGames : {true, false}) {
        create(canIdentifyGames);
        QCOMPARE(open(gameLink.arg(1000) + "?username=nobody"), std::nullopt);
        QCOMPARE(m_source->state(), State::WaitingForUsername);
        m_source->openWithUsername("nobody");
        QCOMPARE(wait(), Code::PlayerNotFound);
    }
}

void TestGameSource::asksForUsernameInTheBrowser()
{
    m_archive.add({});
    create(false);
    QCOMPARE(open(gameLink.arg(1000)), std::nullopt);
    QCOMPARE(m_source->state(), State::WaitingForUsername);
    QVERIFY(m_server->requests.isEmpty());

    // Some links already contain a name.
    QCOMPARE(open(gameLink.arg(1000) + "?username=testplayer"), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
}

void TestGameSource::findsGameByUsername_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("id");
    QTest::newRow("oldest month") << gameLink.arg(10000) << "10000";
    QTest::newRow("middle") << gameLink.arg(11001) << "11001";
    QTest::newRow("next to a month without a live game") << gameLink.arg(13001) << "13001";
    QTest::newRow("newest month") << gameLink.arg(15000) << "15000";
    QTest::newRow("UUID") << gameLink.arg(FakeGame{.id = 13000}.uuid()) << "13000";
    QTest::newRow("daily") << "https://www.chess.com/game/daily/500" << "500";
    QTest::newRow("daily with a low number in a late month") << "https://www.chess.com/game/daily/90" << "90";
}

void TestGameSource::findsGameByUsername()
{
    for (int month = 0; month < 6; ++month) {
        const QDateTime end(QDate(2020, 1 + month, 10), QTime(12, 0), QTimeZone::UTC);
        if (month == 2) { // one month without a live game
            m_archive.add({.id = 400, .end = end, .timeClass = "daily"});
            continue;
        }
        m_archive.add({.id = 10000 + month * 1000, .end = end});
        m_archive.add({.id = 10001 + month * 1000, .end = end});
    }
    m_archive.add({.id = 100, .end = QDateTime(QDate(2020, 2, 11), QTime(12, 0), QTimeZone::UTC), .timeClass = "daily"});
    m_archive.add({.id = 500, .end = QDateTime(QDate(2020, 5, 11), QTime(12, 0), QTimeZone::UTC), .timeClass = "daily"});
    m_archive.add({.id = 90, .end = QDateTime(QDate(2020, 5, 12), QTime(12, 0), QTimeZone::UTC), .timeClass = "daily"});
    create(false);
    QFETCH(QString, text);
    QCOMPARE(open(text), std::nullopt);
    m_source->openWithUsername("testplayer");
    QCOMPARE(wait(), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    QTEST(QString::number(m_loaded.first().games.first().summary->id), "id");
}

void TestGameSource::findsDailyGameInAnyMonth()
{
    // Daily games can take months, so their numbers do not increase with the time they ended.
    const QList<int> ids{100, 50, 60, 200, 210};
    for (int month = 0; month < ids.size(); ++month) {
        m_archive.add({.id = ids[month], .end = QDateTime(QDate(2020, 1 + month, 10), QTime(12, 0), QTimeZone::UTC),
                       .timeClass = "daily"});
    }
    create(false);
    for (const int id : ids) {
        open(QStringLiteral("https://www.chess.com/game/daily/%1").arg(id));
        m_source->openWithUsername("testplayer");
        QCOMPARE(wait(), std::nullopt);
        QCOMPARE(m_loaded.size(), 1);
        QCOMPARE(m_loaded.first().games.first().summary->link(), QUrl(QStringLiteral("https://www.chess.com/game/daily/%1").arg(id)));
    }
}

void TestGameSource::findsOldGameWithFewRequests()
{
    for (int month = 0; month < 150; ++month) {
        const QDateTime end(QDate(2008, 1, 10).addMonths(month), QTime(12, 0), QTimeZone::UTC);
        m_archive.add({.id = 1000 + month, .end = end});
    }
    create(false);
    open(gameLink.arg(1003));
    m_source->openWithUsername("testplayer");
    QCOMPARE(wait(), std::nullopt);
    QCOMPARE(m_loaded.size(), 1);
    QCOMPARE_LE(m_server->requests.size(), 10);
}

void TestGameSource::doesNotFindGameOfOthers()
{
    for (int month = 0; month < 60; ++month) {
        const QDateTime end(QDate(2015, 1, 10).addMonths(month), QTime(12, 0), QTimeZone::UTC);
        m_archive.add({.id = 1000 + 2 * month, .end = end});
    }
    create(false);
    const QList<std::pair<QString, Code>> cases{
        {gameLink.arg(1051), Code::GameNotFound},
        {gameLink.arg(FakeGame{.id = 1051}.uuid()), Code::GameNotAmongRecent},
        {"https://www.chess.com/game/daily/1051", Code::GameNotAmongRecent},
    };
    for (const auto &[text, code] : cases) {
        open(text);
        m_server->requests.clear();
        m_source->openWithUsername("testplayer");
        QCOMPARE(wait(), code);
        QCOMPARE_LE(m_server->requests.size(), 25);
    }
}

void TestGameSource::reportsMissingConnection()
{
    m_server->stop();
    QCOMPARE(open(gameLink.arg(1000)), Code::NoConnection);
}

void TestGameSource::replacesPreviousCall()
{
    m_archive.add({});
    m_archive.liveInfo["1000"] = infoFor({});
    m_source->open("1. e4 Ke7");
    m_source->open(gameLink.arg(1000));
    QTRY_VERIFY(!m_server->requests.isEmpty());
    QCOMPARE(open("1. d4 d5 2. c4 1-0"), std::nullopt);
    QTest::qWait(50);
    QCOMPARE(m_loaded.size(), 1);
    QVERIFY(m_errors.isEmpty());
    QVERIFY(!m_loaded.first().games.first().summary);
}

void TestGameSource::cancels()
{
    m_archive.special["/callback/live/game/1000"] = {.hangs = true};
    m_source->open(gameLink.arg(1000));
    QTRY_VERIFY(!m_server->requests.isEmpty());
    m_source->cancel();
    QCOMPARE(m_source->state(), State::Idle);
    m_source->open("1. e4 *");
    m_source->cancel();
    QTest::qWait(50);
    QVERIFY(m_loaded.isEmpty());
    QVERIFY(m_errors.isEmpty());
}

QTEST_GUILESS_MAIN(TestGameSource)
#include "tst_game_source.moc"
