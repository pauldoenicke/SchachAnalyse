// SPDX-License-Identifier: GPL-3.0-or-later
#include "search_screenshots.h"

#include "album.h"
#include "fake_chesscom.h"

namespace {

void addHistory(FakeArchive &archive)
{
    const QStringList names{"Anna_Beispiel", "BerndMuster", "clara-chess", "Dame_auf_D8", "emil1999", "Ein_ziemlich_langer_Name"};
    const QList<std::pair<QString, QString>> results{{"win", "checkmated"}, {"resigned", "win"}, {"repetition", "repetition"},
                                                     {"win", "timeout"}, {"timeout", "win"}, {"agreed", "agreed"}};
    const QList<std::pair<QString, QString>> times{{"blitz", "180+2"}, {"rapid", "600"}, {"bullet", "60"}, {"daily", "1/259200"}};
    const QDateTime end(QDate(2026, 11, 28), QTime(18, 30), QTimeZone::UTC);
    for (int i = 0; i < 84 * 5; ++i) {
        const bool black = i % 3 == 1;
        const auto &[own, other] = results[i % results.size()];
        const auto &[timeClass, timeControl] = times[i / 2 % times.size()];
        const QString &name = names[i * 5 % names.size()];
        archive.add({.id = 900'000 - i, .white = black ? name : "TestPlayer", .black = black ? "TestPlayer" : name,
                     .whiteResult = black ? other : own, .blackResult = black ? own : other,
                     .end = end.addMonths(-(i / 5)).addDays(-(i % 5) * 4), .timeClass = timeClass, .timeControl = timeControl,
                     .rules = i % 13 == 3 ? "chess960" : "chess", .rated = i % 7 != 2,
                     .whiteRating = 1500 + i * 37 % 400, .blackRating = 1450 + i * 53 % 400,
                     .whiteAccuracy = i % 2 ? 0 : 71.3 + i % 20, .blackAccuracy = 65.8 + i % 25});
    }
}

} // namespace

void saveSearch(Album &album, FakeChessCom &site)
{
    AppWindow &app = album.app();
    const QList<QSize> sizes{{1360, 860}, {1024, 768}, {768, 1024}, {375, 812}, {360, 800}, {812, 375}};
    const QString load = QStringLiteral("load");
    const QString folder = QStringLiteral("/pub/player/%1/games/%2");
    addHistory(site.archive);
    const auto settle = [&app] {
        app.waitForLoader();
        if (!QTest::qWaitFor([&app] { return !app.search()->isLoading(); }))
            qFatal("The search does not end.");
    };
    const auto search = [&](const QString &name) {
        app.loader()->loadText(name);
        settle();
    };
    const auto setFilter = [&] {
        FilterDraft *draft = app.search()->draft();
        draft->clear();
        draft->toggle(0, GameSummary::Win);
        draft->toggle(0, GameSummary::Draw);
        draft->toggle(2, GameSummary::Blitz);
        draft->setFrom(QStringLiteral("01.01.2021"));
        app.search()->applyFilter();
        settle();
    };
    const auto saveAll = [&](const QString &name, const QList<QSize> &windows) {
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            album.setLook(mode);
            for (const QSize &size : windows)
                album.save(QStringLiteral("search-%1-%2x%3-%4").arg(name).arg(size.width()).arg(size.height()).arg(look), size, load);
        }
        album.setLook(Appearance::Light);
    };
    const auto openSheet = [&app] { QMetaObject::invokeMethod(app.item(QStringLiteral("SearchPage")), "openFilter"); };
    const QList<QSize> few{sizes[0], sizes[3], sizes[5]};

    // First, because old months only come from the server once.
    site.archive.special[folder.arg("testplayer", "2026/09")] = {200, "{"};
    search(QStringLiteral("TestPlayer"));
    saveAll(QStringLiteral("skipped"), few);
    // A filter that needs older months
    site.archive.special[folder.arg("testplayer", "2025/12")] = {.hangs = true};
    app.search()->toggleFilter(2, GameSummary::Daily);
    QTest::qWait(300);
    saveAll(QStringLiteral("filtering"), few);
    app.search()->clearFilter();
    app.search()->cancel();
    site.archive.special[folder.arg("testplayer", "2026/09")] = {.hangs = true};
    app.loader()->loadText(QStringLiteral("TestPlayer"));
    QTest::qWait(200);
    saveAll(QStringLiteral("loading"), few);
    site.archive.special.clear();
    app.search()->cancel();

    search(QStringLiteral("TestPlayer"));
    saveAll(QStringLiteral("results"), sizes);
    setFilter();
    saveAll(QStringLiteral("filtered"), few);
    openSheet();
    saveAll(QStringLiteral("sheet"), sizes);
    QTest::keyClick(app.window(), Qt::Key_Escape);
    QTest::qWait(300);
    for (const QSize &size : sizes) {
        album.setLook(Appearance::Light, 200);
        album.save(QStringLiteral("search-text200-results-%1x%2").arg(size.width()).arg(size.height()), size, load);
        openSheet();
        album.save(QStringLiteral("search-text200-sheet-%1x%2").arg(size.width()).arg(size.height()), size, load);
        QTest::keyClick(app.window(), Qt::Key_Escape);
        QTest::qWait(300);
        album.setLook(Appearance::Light);
    }
    app.search()->draft()->setOpponent(QStringLiteral("Xaver"));
    app.search()->applyFilter();
    settle();
    saveAll(QStringLiteral("nothing-yet"), few);
    while (app.search()->canLoadMore()) {
        app.search()->loadMore();
        settle();
    }
    saveAll(QStringLiteral("no-match"), few);
    app.search()->clearFilter();
    settle();

    site.archive.special[folder.arg("neu", "archives")] = {.hangs = true};
    app.loader()->loadText(QStringLiteral("Neu"));
    QTest::qWait(200);
    saveAll(QStringLiteral("start"), few);
    site.archive.special.clear();

    site.archive.special[folder.arg("geschlossen", "archives")] = {410};
    search(QStringLiteral("Geschlossen"));
    saveAll(QStringLiteral("closed"), few);
    search(QStringLiteral("Vertippt"));
    saveAll(QStringLiteral("not-found"), few);

    // From here on the links
    site.archive.special[QStringLiteral("/callback/live/game/5")] = {500};
    app.loader()->loadText(QStringLiteral("https://www.chess.com/game/live/5"));
    settle();
    saveAll(QStringLiteral("question"), few);
    app.loader()->submitUsername(QStringLiteral("Vertippt"));
    settle();
    saveAll(QStringLiteral("question-wrong"), few);
    app.loader()->cancel();
    site.archive.liveInfo[QStringLiteral("6")] = {{"id", 6}, {"isFinished", false}, {"type", "chess"},
                                                  {"pgnHeaders", QJsonObject{{"White", "TestPlayer"}, {"Black", "Anna_Beispiel"}}}};
    QTest::keyClick(app.window(), Qt::Key_L, Qt::ControlModifier);
    app.loader()->loadText(QStringLiteral("https://www.chess.com/game/live/6"));
    settle();
    saveAll(QStringLiteral("running"), few);

    search(QStringLiteral("TestPlayer"));
    app.loader()->loadSearchResult(1);
    settle();
    for (const QSize &size : sizes)
        album.save(QStringLiteral("search-analysis-%1x%2").arg(size.width()).arg(size.height()), size);

    site.archive.special[QStringLiteral("/callback/live/game/7")] = {.hangs = true};
    app.loader()->loadText(QStringLiteral("https://www.chess.com/game/live/7"));
    for (const QSize &size : few)
        album.save(QStringLiteral("search-fetching-%1x%2").arg(size.width()).arg(size.height()), size);
    app.loader()->cancel();

    site.server.stop();
    search(QStringLiteral("TestPlayer"));
    saveAll(QStringLiteral("offline"), few);
    search(QStringLiteral("Unbekannt"));
    saveAll(QStringLiteral("no-connection"), few);
    site.server.start();

    // Last, because all further requests have to wait.
    site.archive.special[folder.arg("neu", "archives")] = {429, {}, {"Retry-After: 100"}};
    app.loader()->loadText(QStringLiteral("Neu"));
    QTest::qWait(200);
    saveAll(QStringLiteral("waiting"), few);
    app.search()->cancel();
}
