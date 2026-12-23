// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/search/game_search.h"
#include "tests/sources/fake_archive.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace std::chrono_literals;
using Code = SourceError::Code;
using State = GameSearch::State;

class TestGameSearch : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void showsNewestFirst();
    void providesRoles();
    void loadsOlderMonthsOnDemand();
    void stopsSearchingAfterAWhile();
    void filters_data();
    void filters();
    void changingTheFilterAsksOnce();
    void jumpsToDates();
    void closesGapsAfterDateFilter();
    void survivesCallsDuringSignals_data();
    void survivesCallsDuringSignals();
    void asksAgainOnlyForCurrentMonth();
    void keepsFilterForNextPlayer();
    void reportsPlayers_data();
    void reportsPlayers();
    void acceptsEmptyMonths();
    void acceptsPlayerWithoutGames();
    void skipsDamagedMonths();
    void continuesAfterFailure();
    void cancels();
    void switchesPlayers();
    void worksOffline();

private:
    void search(const QString &player = "testplayer")
    {
        m_search->search(player);
        waitUntilDone();
    }
    void waitUntilDone() { QTRY_VERIFY_WITH_TIMEOUT(m_search->state() != State::Loading, 20s); }
    QStringList ids() const
    {
        QStringList ids;
        for (int row = 0; row < m_search->rowCount(); ++row)
            ids.append(QString::number(m_search->summary(row).id));
        return ids;
    }
    int requestedMonths() const
    {
        return int(m_server->paths().filter(QRegularExpression("/games/[0-9]{4}/[0-9]{2}$")).size());
    }
    // One month per step back from May 2020, each with a number of games
    void addMonths(int count, int games = 1);

    FakeArchive m_archive;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<TestServer> m_server;
    std::unique_ptr<HttpClient> m_client;
    std::unique_ptr<ChessComApi> m_api;
    std::unique_ptr<GameSearch> m_search;
};

void TestGameSearch::init()
{
    m_archive = {};
    m_folder = std::make_unique<QTemporaryDir>();
    m_server = std::make_unique<TestServer>([this](const TestRequest &request) { return m_archive(request); });
    HttpSettings settings;
    settings.servers = {m_server->url()};
    settings.cacheFolder = m_folder->path();
    settings.retryDelay = 1ms;
    m_client = std::make_unique<HttpClient>(settings);
    m_api = std::make_unique<ChessComApi>(*m_client, ChessComServers{m_server->url(), m_server->url()});
    m_search = std::make_unique<GameSearch>(*m_api);
    // Checks all signals and results of the model.
    new QAbstractItemModelTester(m_search.get(), QAbstractItemModelTester::FailureReportingMode::Fatal, m_search.get());
}

void TestGameSearch::cleanup()
{
    m_search.reset();
    m_api.reset();
    m_client.reset();
    QCOMPARE_LE(m_server->mostOpenRequests, 1);
}

void TestGameSearch::addMonths(int count, int games)
{
    for (int month = 0; month < count; ++month) {
        for (int game = 0; game < games; ++game) {
            m_archive.add({.id = 100'000 - month * 1000 - game,
                           .end = QDateTime(QDate(2020, 5, 20).addMonths(-month), QTime(12, 0), QTimeZone::UTC).addSecs(-game)});
        }
    }
}

void TestGameSearch::showsNewestFirst()
{
    addMonths(2, 2);
    QSignalSpy changed(m_search.get(), &GameSearch::changed);
    search();
    QCOMPARE(ids(), (QStringList{"100000", "99999", "99000", "98999"}));
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->searchedMonths(), 2);
    QCOMPARE(m_search->totalMonths(), 2);
    QVERIFY(!changed.isEmpty());
}

void TestGameSearch::providesRoles()
{
    m_archive.add({.white = "Opponent_1", .black = "TestPlayer", .rated = false});
    search();
    const QModelIndex row = m_search->index(0);
    const auto value = [&](const QByteArray &name) { return row.data(m_search->roleNames().key(name)); };
    QCOMPARE(value("opponent"), "Opponent_1");
    QCOMPARE(value("color"), int(GameSummary::Black));
    QCOMPARE(value("outcome"), int(GameSummary::Loss));
    QCOMPARE(value("reason"), int(GameSummary::Resignation));
    QCOMPARE(value("playerRating"), 1400);
    QCOMPARE(value("opponentRating"), 1500);
    QVERIFY(!value("playerAccuracy").isValid());
    QCOMPARE(value("timeClass"), int(GameSummary::Blitz));
    QCOMPARE(value("baseSeconds"), 180);
    QCOMPARE(value("incrementSeconds"), 2);
    QCOMPARE(value("rated"), false);
    QCOMPARE(value("endTime"), FakeGame().end);
    QCOMPARE(value("link"), QUrl("https://www.chess.com/game/live/1000"));
    QCOMPARE(value("variant"), "");
}

void TestGameSearch::loadsOlderMonthsOnDemand()
{
    addMonths(150, 30);
    search();
    QCOMPARE(requestedMonths(), 2);
    QCOMPARE(m_search->rowCount(), 60);
    QCOMPARE(m_search->totalMonths(), 150);

    // This is what a ListView does at the end of the list.
    QVERIFY(m_search->canFetchMore({}));
    m_search->fetchMore({});
    waitUntilDone();
    QCOMPARE(requestedMonths(), 4);
    QCOMPARE(m_search->rowCount(), 120);
}

void TestGameSearch::stopsSearchingAfterAWhile()
{
    addMonths(30);
    m_archive.add({.id = 1, .black = "Rare_Name", .end = QDateTime(QDate(2018, 6, 10), QTime(12, 0), QTimeZone::UTC)});
    m_search->setFilter({.opponent = "rare"});
    search();
    QCOMPARE(m_search->state(), State::Paused);
    QCOMPARE(m_search->searchedMonths(), 12);
    QCOMPARE(m_search->rowCount(), 0);
    // The list must not go on by itself.
    QVERIFY(!m_search->canFetchMore({}));

    m_search->loadMore();
    waitUntilDone();
    QCOMPARE(m_search->searchedMonths(), 24);
    QCOMPARE(ids(), QStringList{"1"});
    m_search->loadMore();
    waitUntilDone();
    QCOMPARE(m_search->state(), State::Complete);
}

void TestGameSearch::filters_data()
{
    QTest::addColumn<GameFilter>("filter");
    QTest::addColumn<QStringList>("expected");
    QTest::newRow("nothing") << GameFilter{} << QStringList{"5", "4", "3", "2", "1"};
    QTest::newRow("opponent") << GameFilter{.opponent = " aNN"} << QStringList{"4", "2"};
    QTest::newRow("not the player") << GameFilter{.opponent = "testplayer"} << QStringList{};
    QTest::newRow("wins") << GameFilter{.outcomes = GameSummary::Win} << QStringList{"4", "1"};
    QTest::newRow("wins and draws") << GameFilter{.outcomes = GameSummary::Win | GameSummary::Draw}
                                    << QStringList{"4", "3", "1"};
    QTest::newRow("black") << GameFilter{.colors = GameSummary::Black} << QStringList{"4"};
    QTest::newRow("daily and rapid") << GameFilter{.timeClasses = GameSummary::Daily | GameSummary::Rapid}
                                     << QStringList{"5", "3"};
    QTest::newRow("casual") << GameFilter{.ratings = GameSummary::Casual} << QStringList{"2"};
    QTest::newRow("dates") << GameFilter{.from = QDate(2020, 5, 2), .to = QDate(2020, 5, 3)} << QStringList{"3", "2"};
    QTest::newRow("combined") << GameFilter{.opponent = "ann", .outcomes = GameSummary::Loss} << QStringList{"2"};
}

void TestGameSearch::filters()
{
    const auto day = [](int day) { return QDateTime(QDate(2020, 5, day), QTime(12, 0)); }; // local time
    m_archive.add({.id = 1, .black = "Bob", .end = day(1)});
    m_archive.add({.id = 2, .black = "Anna", .whiteResult = "timeout", .blackResult = "win", .end = day(2), .rated = false});
    m_archive.add({.id = 3, .black = "Bob", .whiteResult = "agreed", .blackResult = "agreed", .end = day(3), .timeClass = "rapid"});
    m_archive.add({.id = 4, .white = "Hannah", .black = "TestPlayer", .whiteResult = "checkmated", .blackResult = "win", .end = day(4)});
    m_archive.add({.id = 5, .black = "Bob", .whiteResult = "resigned", .blackResult = "win", .end = day(5), .timeClass = "daily"});
    search();
    QFETCH(GameFilter, filter);
    m_search->setFilter(filter);
    waitUntilDone();
    QTEST(ids(), "expected");
    // The games were already there.
    QCOMPARE(requestedMonths(), 1);
}

void TestGameSearch::changingTheFilterAsksOnce()
{
    addMonths(5);
    const QString path = QStringLiteral("/pub/player/testplayer/games/2020/04");
    m_archive.special[path] = {.hangs = true};
    m_search->search("testplayer");
    QTRY_COMPARE(m_server->paths().count(path), 1);
    QCOMPARE(m_search->rowCount(), 1);
    for (int change = 0; change < 20; ++change) {
        m_search->setFilter({.colors = change % 2 ? GameSummary::White : GameSummary::Black});
        QCOMPARE(m_search->rowCount(), change % 2); // What is there already is filtered at once.
        QCOMPARE(m_search->state(), State::Loading);
        QTest::qWait(2);
    }
    QCOMPARE(m_server->paths().count(path), 1);

    // Stopping and going on still works.
    m_search->cancel();
    QCOMPARE(m_search->state(), State::Paused);
    m_archive.special.clear();
    m_search->loadMore();
    waitUntilDone();
    QCOMPARE(m_search->rowCount(), 5);
    QCOMPARE(m_search->state(), State::Complete);
}

void TestGameSearch::jumpsToDates()
{
    addMonths(100);
    m_search->setFilter({.from = QDate(2015, 3, 1), .to = QDate(2015, 4, 30)});
    search();
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->rowCount(), 2);
    QCOMPARE(m_search->totalMonths(), 4); // with the neighbors because of the time zones
    QCOMPARE(requestedMonths(), 4);
}

void TestGameSearch::closesGapsAfterDateFilter()
{
    addMonths(5, 30);
    m_search->setFilter({.from = QDate(2020, 1, 10), .to = QDate(2020, 1, 25)});
    search();
    QCOMPARE(m_search->rowCount(), 30);
    m_search->setFilter({});
    waitUntilDone();
    m_search->loadMore();
    waitUntilDone();
    m_search->loadMore();
    waitUntilDone();
    QCOMPARE(m_search->rowCount(), 150);
    for (int row = 1; row < m_search->rowCount(); ++row)
        QVERIFY(m_search->summary(row - 1).endTime > m_search->summary(row).endTime);
    QCOMPARE(requestedMonths(), 5);
}

void TestGameSearch::survivesCallsDuringSignals_data()
{
    QTest::addColumn<int>("call");
    QTest::newRow("loadMore") << 0;
    QTest::newRow("filter") << 1;
    QTest::newRow("cancel") << 2;
    QTest::newRow("search") << 3;
}

void TestGameSearch::survivesCallsDuringSignals()
{
    QFETCH(int, call);
    addMonths(5, 30);
    search();
    // Views react to new rows right away.
    int calls = 0;
    connect(m_search.get(), &GameSearch::rowsInserted, this, [&] {
        if (++calls > 3)
            return;
        switch (call) {
        case 0: m_search->loadMore(); break;
        case 1: m_search->setFilter({.outcomes = calls}); break;
        case 2: m_search->cancel(); break;
        case 3: m_search->search("testplayer"); break;
        }
    });
    m_search->setFilter({.colors = GameSummary::White});
    waitUntilDone();
    if (call == 2)
        QCOMPARE(m_search->state(), State::Paused);
    m_search->disconnect(this);
    m_search->setFilter({});
    for (int step = 0; step < 5; ++step) {
        m_search->loadMore();
        waitUntilDone();
    }
    QCOMPARE(m_search->rowCount(), 150);
    for (int row = 1; row < m_search->rowCount(); ++row)
        QVERIFY(m_search->summary(row - 1).endTime > m_search->summary(row).endTime);
    if (call != 3)
        QCOMPARE(requestedMonths(), 5);
}

void TestGameSearch::asksAgainOnlyForCurrentMonth()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    m_archive.add({.id = 2, .end = now});
    m_archive.add({.id = 1, .end = now.addMonths(-3)});
    search();
    QCOMPARE(m_search->rowCount(), 2);
    m_archive.add({.id = 3, .end = now});
    m_server->requests.clear();
    search();
    QCOMPARE(m_search->rowCount(), 3);
    QCOMPARE(m_server->paths(), (QStringList{"/pub/player/testplayer/games/archives",
                                             "/pub/player/testplayer/games/" + now.toString(u"yyyy/MM")}));
}

void TestGameSearch::keepsFilterForNextPlayer()
{
    m_archive.add({.id = 1});
    m_archive.add({.id = 2, .black = "Rare_Name"});
    m_search->setFilter({.opponent = "rare"});
    search("nobody");
    search();
    QCOMPARE(ids(), QStringList{"2"});
}

void TestGameSearch::reportsPlayers_data()
{
    QTest::addColumn<QString>("player");
    QTest::addColumn<TestResponse>("archives");
    QTest::addColumn<int>("code");
    const TestResponse missing{404, R"({"code":0,"message":"User not found."})"};
    QTest::newRow("not found") << "nobody" << missing << int(Code::PlayerNotFound);
    QTest::newRow("gone") << "testplayer" << TestResponse{410} << int(Code::AccountClosed);
    QTest::newRow("closed without games") << "testplayer" << TestResponse{200, R"({"archives":[]})"} << int(Code::AccountClosed);
    QTest::newRow("404 without explanation") << "testplayer" << TestResponse{404, "<html>"} << int(Code::InvalidResponse);
    QTest::newRow("damaged") << "testplayer" << TestResponse{200, "{"} << int(Code::InvalidResponse);
    QTest::newRow("failure") << "testplayer" << TestResponse{503} << int(Code::ServerFailure);
    QTest::newRow("too many requests") << "testplayer" << TestResponse{429, {}, {"Retry-After: 0"}} << int(Code::RateLimited);
    QTest::newRow("not a name") << "a/b" << missing << int(Code::InvalidUsername);
    QTest::newRow("no name") << "" << missing << int(Code::InvalidUsername);
}

void TestGameSearch::reportsPlayers()
{
    QFETCH(QString, player);
    QFETCH(TestResponse, archives);
    m_archive.special["/pub/player/testplayer/games/archives"] = archives;
    m_archive.special["/pub/player/testplayer"] = {200, R"({"status":"closed:abuse"})"};
    search(player);
    QCOMPARE(m_search->state(), State::Failed);
    QVERIFY(m_search->error());
    QTEST(int(m_search->error()->code), "code");
}

void TestGameSearch::acceptsEmptyMonths()
{
    addMonths(1);
    m_archive.months["2020/06"] = {};
    search();
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->rowCount(), 1);
    QCOMPARE(m_search->skippedMonths(), 0);
}

void TestGameSearch::acceptsPlayerWithoutGames()
{
    m_archive.special["/pub/player/testplayer"] = {200, R"({"status":"basic"})"};
    search();
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->rowCount(), 0);
    QVERIFY(!m_search->error());
}

void TestGameSearch::skipsDamagedMonths()
{
    addMonths(3);
    m_archive.special["/pub/player/testplayer/games/2020/04"] = {200, "{\"games\":[{\"url"};
    m_archive.months["2020/03"].append({.white = "Somebody_Else"});
    search();
    QCOMPARE(m_search->skippedGames(), 1);
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->rowCount(), 2);
    QCOMPARE(m_search->skippedMonths(), 1);

    // The damaged answer must not remain in the cache.
    m_archive.special.clear();
    search();
    QCOMPARE(m_search->rowCount(), 3);
    QCOMPARE(m_search->skippedMonths(), 0);
}

void TestGameSearch::continuesAfterFailure()
{
    addMonths(3);
    m_archive.special["/pub/player/testplayer/games/2020/04"] = {500};
    search();
    QCOMPARE(m_search->state(), State::Failed);
    QCOMPARE(m_search->error()->code, Code::ServerFailure);
    QCOMPARE(m_search->rowCount(), 1);
    QVERIFY(!m_search->canFetchMore({}));

    m_archive.special.clear();
    m_search->loadMore();
    waitUntilDone();
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->rowCount(), 3);
    QVERIFY(!m_search->error());
}

void TestGameSearch::cancels()
{
    addMonths(3);
    m_archive.special["/pub/player/testplayer/games/2020/04"] = {.hangs = true};
    m_search->search("testplayer");
    QTRY_COMPARE(requestedMonths(), 2);
    m_search->cancel();
    QCOMPARE(m_search->state(), State::Paused);
    QCOMPARE(m_search->rowCount(), 1);

    m_archive.special.clear();
    m_search->loadMore();
    waitUntilDone();
    QCOMPARE(m_search->rowCount(), 3);
}

void TestGameSearch::switchesPlayers()
{
    addMonths(3);
    m_archive.special["/pub/player/other/games/archives"] =
        {200, R"({"archives":["https://api.chess.com/pub/player/other/games/2020/05"]})"};
    m_archive.special["/pub/player/other/games/2020/05"] =
        {200, FakeArchive::monthJson({{.id = 7, .white = "Other"}})};
    m_search->search("testplayer");
    QTRY_VERIFY(requestedMonths() >= 1); // in the middle of loading
    m_search->search("nobody");
    m_search->search("other");
    waitUntilDone();
    QCOMPARE(m_search->state(), State::Complete);
    QCOMPARE(m_search->player(), "other");
    QCOMPARE(ids(), QStringList{"7"});
    QTest::qWait(50);
    QCOMPARE(ids(), QStringList{"7"});
}

void TestGameSearch::worksOffline()
{
    addMonths(2);
    search();
    QVERIFY(!m_search->isOffline());
    m_server->stop();
    search();
    QVERIFY(m_search->isOffline());
    QCOMPARE(m_search->rowCount(), 2);
    search("other");
    QCOMPARE(m_search->state(), State::Failed);
    QCOMPARE(m_search->error()->code, Code::NoConnection);
    QVERIFY(!m_search->isOffline());
}

QTEST_GUILESS_MAIN(TestGameSearch)
#include "tst_game_search.moc"
