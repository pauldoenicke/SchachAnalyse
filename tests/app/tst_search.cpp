// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_chesscom.h"
#include "search/game_text.h"
#include "tests/app/wide_font.h"

#include <QClipboard>
#include <QDropEvent>
#include <QMimeData>
#include <QPointingDevice>
#include <QQmlContext>
#include <QQmlProperty>
#include <QScopeGuard>

#include <utility>

namespace {

const QString kLink = QStringLiteral("https://www.chess.com/game/live/1000");
const QString kArchives = QStringLiteral("/pub/player/testplayer/games/archives");

} // namespace

#define WAIT_FOR(...) QVERIFY2(AppWindow::waitUntil([&] { return bool(__VA_ARGS__); }), #__VA_ARGS__)
#define WAIT_FOR_VALUE(actual, expected) \
    do { \
        AppWindow::waitUntil([&] { return (actual) == (expected); }); \
        QCOMPARE(actual, expected); \
    } while (false)

class TestSearch : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void typedNameShowsGames();
    void rowTellsEverything_data();
    void rowTellsEverything();
    void variantCannotBeLoaded();
    void loadsMoreWhenScrolling();
    void loadsMoreWithTheButton();
    void searchCanBeStopped();
    void filterSheet();
    void quickFilters();
    void quickFiltersByKeyboard();
    void opponentWaitsForAPause();
    void quickFiltersOnThePhone();
    void quickFiltersWithLittleSpace_data();
    void quickFiltersWithLittleSpace();
    void filterProblems();
    void lastDays();
    void nothingMatches();
    void openGameAndGoBack();
    void goingBackEndsAtTheBoard();
    void boardTurnsBackForOtherGames();
    void unsavedMovesAreAskedAbout();
    void newGameStopsTheRequest();
    void failures_data();
    void failures();
    void failureInTheMiddle();
    void waitsWhenAskedTo();
    void offline();
    void skippedMonths();
    void runningGameIsRefused();
    void linkAsksForTheName();
    void linkCanBeCancelled();
    void changesPlayerWhileLoading();
    void recentPlayers();
    void keyboard();
    void touch();
    void rotationKeepsPositionAndFilter();
    void largeHistoryStaysFast();
    void sheetAvoidsTheSystemAreas();
    void fileNeverSearches();
    void quittingWhileWaiting();
    void newInputReplacesTheChoice();
    void linkIsShownEverywhere();
    void droppedLink();
    void forgottenPlayerStaysForgotten();
    void arrivingGameClosesTheFilter();
    void listIsNotShownTwice();
    void newGameIsNotReplacedByTheRequest();
    void cancelledGameLeavesNothingBehind();
    void failedRowShowsTheReason();
    void rowTellsThatItLoads();
    void timeControls_data();
    void timeControls();
    void fitsEveryWindow_data();
    void fitsEveryWindow();

private:
    QString view() { return app_->window()->property("view").toString(); }
    QQuickItem *text(const QString &text) { app_->window()->grabWindow(); return app_->itemWithText(text); }
    void press(const QString &label)
    {
        QQuickItem *button = text(label);
        QVERIFY2(button, qPrintable(label));
        app_->click(button);
    }
    // Button for a filter. The sheet is above everything else and has some of them a second time.
    QQuickItem *option(const QString &name)
    {
        QQuickItem *last = nullptr;
        QList<QQuickItem *> open{app_->window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeFirst();
            if (!item->isVisible())
                continue;
            if (item->property("text").toString() == name && item->property("chosen").isValid())
                last = item;
            open = item->childItems() + open;
        }
        return last;
    }
    QQuickItem *list() { return app_->item("SearchPage")->property("list").value<QQuickItem *>(); }
    int rows() { return app_->search()->results()->rowCount(); }
    void waitForSearch() { WAIT_FOR(!app_->search()->isLoading()); }
    void search(const QString &name = "TestPlayer")
    {
        app_->load(name);
        waitForSearch();
        app_->window()->grabWindow();
        QCoreApplication::processEvents(); // The list moves to its beginning.
    }
    bool flipped() { return app_->item("Board")->property("flipped").toBool(); }

    std::unique_ptr<FakeChessCom> site_;
    std::unique_ptr<AppWindow> app_;
};

void TestSearch::init()
{
    QSettings().clear();
    site_ = std::make_unique<FakeChessCom>();
    app_ = std::make_unique<AppWindow>(site_->settings());
    QVERIFY(app_->open());
}

void TestSearch::cleanup()
{
    QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
    app_.reset();
}

void TestSearch::typedNameShowsGames()
{
    site_->addMonths(3);
    QTest::keyClick(app_->window(), Qt::Key_L, Qt::ControlModifier);
    for (const char key : QByteArray("testplayer"))
        QTest::keyClick(app_->window(), key);
    QVERIFY(text("Erkannt: Benutzername auf Chess.com"));
    QTest::keyClick(app_->window(), Qt::Key_Return);
    WAIT_FOR_VALUE(rows(), 3);
    waitForSearch();
    QCOMPARE(view(), "load");
    QVERIFY(text("Partien von testplayer"));
    QVERIFY(text("3 von 3 Monaten durchsucht"));
    // Newest first
    const double first = AppWindow::area(text("Opponent_0_0 (1400)")).top();
    QVERIFY(first < AppWindow::area(text("Opponent_1_0 (1400)")).top());
}

void TestSearch::rowTellsEverything_data()
{
    QTest::addColumn<QString>("own");
    QTest::addColumn<QString>("other");
    QTest::addColumn<QString>("result");
    QTest::addColumn<QString>("outcome");
    QTest::newRow("win") << "win" << "checkmated" << "Sieg · Matt" << "win";
    QTest::newRow("draw") << "repetition" << "repetition" << "Remis · Stellungswiederholung" << "draw";
    QTest::newRow("loss") << "timeout" << "win" << "Niederlage · Zeit abgelaufen" << "loss";
}

void TestSearch::rowTellsEverything()
{
    QFETCH(QString, own);
    QFETCH(QString, other);
    QFETCH(QString, result);
    QFETCH(QString, outcome);
    site_->archive.add({.white = "Anna_Beispiel", .black = "TestPlayer", .whiteResult = other, .blackResult = own, .rated = false,
                        .whiteAccuracy = 71.3, .blackAccuracy = 88.4});
    search();
    QVERIFY(text("Anna_Beispiel (1500)"));
    QVERIFY(text(result));
    QVERIFY(text("Schwarz · Blitz 3+2 · " + dateText(FakeGame().end.toLocalTime().date()) + " · Ungewertet"));
    QVERIFY(text("Genauigkeit 88,4 % gegen 71,3 %"));
    QCOMPARE(app_->item("SearchResult")->property("outcome").toString(), outcome);
}

void TestSearch::variantCannotBeLoaded()
{
    site_->archive.add({.rules = "chess960"});
    search();
    QVERIFY(text("1 von 1 Monat durchsucht"));
    QVERIFY(text("Variante Chess960, nicht ladbar"));
    site_->server.requests.clear();
    app_->click(app_->item("SearchResult"));
    QTest::qWait(30);
    QCOMPARE(view(), "load");
    QVERIFY(site_->server.requests.isEmpty());
}

void TestSearch::loadsMoreWhenScrolling()
{
    site_->addMonths(10, 30);
    search();
    QCOMPARE(rows(), 60);
    QVERIFY(text("2 von 10 Monaten durchsucht"));
    QMetaObject::invokeMethod(list(), "positionViewAtEnd");
    WAIT_FOR(rows() > 60);
    waitForSearch();
    QCOMPARE(rows(), 120);
}

void TestSearch::loadsMoreWithTheButton()
{
    site_->addMonths(10, 30);
    search();
    press("Weitere laden");
    WAIT_FOR_VALUE(rows(), 120);
}

void TestSearch::searchCanBeStopped()
{
    site_->addMonths(3);
    site_->archive.special["/pub/player/testplayer/games/2020/04"] = {.hangs = true};
    app_->loader()->loadText("testplayer");
    WAIT_FOR_VALUE(rows(), 1);
    QVERIFY(text("1 von 3 Monaten durchsucht"));
    press("Abbrechen");
    QVERIFY(!app_->search()->isLoading());
    QCOMPARE(rows(), 1);
    site_->archive.special.clear();
    press("Weitere laden");
    WAIT_FOR_VALUE(rows(), 3);
}

void TestSearch::filterSheet()
{
    site_->archive.add({.id = 1, .black = "Anna"});
    site_->archive.add({.id = 2, .black = "Hannah", .whiteResult = "resigned", .blackResult = "win", .timeClass = "rapid"});
    site_->archive.add({.id = 3, .black = "Bernd", .rated = false});
    search();
    QCOMPARE(rows(), 3);
    QTest::keyClick(app_->window(), Qt::Key_F, Qt::ControlModifier);
    WAIT_FOR(text("Anwenden"));
    app_->click(option("Niederlage"));
    app_->click(option("Schnellschach"));
    QCOMPARE(rows(), 3); // only with the button
    press("Anwenden");
    WAIT_FOR(!text("Anwenden"));
    QCOMPARE(rows(), 1);
    // The buttons above the list show the same.
    QVERIFY(text("Niederlage")->property("chosen").toBool());
    QVERIFY(text("Schnellschach")->property("chosen").toBool());
    QVERIFY(!text("Sieg")->property("chosen").toBool());
    QVERIFY(text("Filter (2)"));
    // Without color, there is a check mark.
    QVERIFY(text("Niederlage")->implicitWidth() > text("Sieg")->implicitWidth());
    // The sheet shows the filter in use, and leaving it changes nothing.
    app_->click(app_->item("FilterButton"));
    WAIT_FOR(text("Anwenden"));
    QVERIFY(option("Niederlage")->property("chosen").toBool());
    press("Leeren");
    QVERIFY(!option("Niederlage")->property("chosen").toBool());
    QTest::keyClick(app_->window(), Qt::Key_Escape);
    WAIT_FOR(!text("Anwenden"));
    QCOMPARE(view(), "load");
    QCOMPARE(rows(), 1);
    // One tap removes everything.
    press("Alle Filter entfernen");
    QCOMPARE(rows(), 3);

    app_->search()->draft()->setOpponent(" ann ");
    QVERIFY(app_->search()->applyFilter());
    QCOMPARE(rows(), 2);
    QCOMPARE(app_->search()->filters(), QStringList{"Gegner „ann“"});
}

void TestSearch::quickFilters()
{
    site_->archive.add({.id = 1, .black = "Anna"});
    site_->archive.add({.id = 2, .black = "Hannah", .whiteResult = "resigned", .blackResult = "win", .timeClass = "rapid"});
    site_->archive.add({.id = 3, .white = "Bernd", .black = "TestPlayer", .whiteResult = "agreed", .blackResult = "agreed", .timeClass = "bullet"});
    search();
    QCOMPARE(app_->search()->quickFilters().size(), 9);
    QVERIFY(text("Filter"));
    site_->server.requests.clear();
    const auto expect = [&](const char *name, int count) {
        app_->click(option(name));
        QCOMPARE(rows(), count); // at once
        app_->click(option(name));
        QCOMPARE(rows(), 3);
    };
    expect("Sieg", 1);
    expect("Remis", 1);
    expect("Niederlage", 1);
    expect("Weiß", 2);
    expect("Schwarz", 1);
    expect("Bullet", 1);
    expect("Blitz", 1);
    expect("Schnellschach", 1);
    expect("Täglich", 0);
    QVERIFY(site_->server.requests.isEmpty()); // Everything was there already.
    app_->click(option("Sieg"));
    app_->click(option("Remis"));
    QCOMPARE(rows(), 2);
    QVERIFY(text("Filter (2)"));

    // Restrictions without a button of their own are named.
    app_->search()->editFilter();
    app_->search()->draft()->toggle(3, GameSummary::Rated);
    QVERIFY(app_->search()->applyFilter());
    app_->window()->grabWindow();
    QVERIFY(text("Gewertet"));
    QVERIFY(text("Filter (3)"));
    press("Alle Filter entfernen");
    QCOMPARE(rows(), 3);
    QVERIFY(!text("Gewertet"));
}

void TestSearch::quickFiltersByKeyboard()
{
    site_->archive.add({.id = 1, .black = "Anna"});
    site_->archive.add({.id = 2, .black = "Hannah", .whiteResult = "resigned", .blackResult = "win"});
    site_->archive.add({.id = 3, .black = "Bernd"});
    for (const QSize size : {QSize(1360, 860), QSize(375, 812), QSize(812, 375)}) {
        app_->resize(size);
        search();
        QQuickItem *field = app_->item("QuickFilters")->findChild<QQuickItem *>("opponent");
        field->forceActiveFocus(Qt::TabFocusReason);
        for (const char key : QByteArray("ann"))
            QTest::keyClick(app_->window(), key);
        QTest::keyClick(app_->window(), Qt::Key_Return);
        QCOMPARE(rows(), 2); // without waiting
        QCOMPARE(view(), "load"); // and without opening a game
        QTest::keyClick(app_->window(), Qt::Key_Tab);
        QTest::keyClick(app_->window(), Qt::Key_Space);
        QVERIFY(option("Sieg")->property("chosen").toBool());
        QCOMPARE(rows(), 1);
        // The focus stays, also far to the right.
        for (int step = 0; step < 8; ++step)
            QTest::keyClick(app_->window(), Qt::Key_Tab);
        QTest::keyClick(app_->window(), Qt::Key_Space);
        QVERIFY(option("Täglich")->property("chosen").toBool());
        QVERIFY(option("Täglich")->hasActiveFocus());
        app_->window()->grabWindow();
        const QRectF area = AppWindow::area(option("Täglich"));
        QVERIFY2(area.left() >= 0 && area.right() <= size.width(), QByteArray::number(area.right()));
        app_->search()->clearFilter();
        QCOMPARE(field->property("text").toString(), "");
        QCOMPARE(rows(), 3);
    }
}

void TestSearch::opponentWaitsForAPause()
{
    site_->archive.add({.id = 1, .black = "Anna"});
    site_->archive.add({.id = 2, .black = "Bernd"});
    search();
    int changes = 0;
    connect(static_cast<QAbstractItemModel *>(app_->search()->results()), &QAbstractItemModel::modelReset, this, [&changes] { ++changes; });
    app_->item("QuickFilters")->findChild<QQuickItem *>("opponent")->forceActiveFocus();
    for (const char key : QByteArray("bern"))
        QTest::keyClick(app_->window(), key);
    QCOMPARE(changes, 0);
    WAIT_FOR_VALUE(rows(), 1);
    QCOMPARE(changes, 1);
    QCOMPARE(app_->search()->opponent(), "bern");
    // The sheet shows it, too, even if it is opened during the pause.
    QTest::keyClick(app_->window(), 'd');
    app_->click(app_->item("FilterButton"));
    WAIT_FOR(text("Anwenden"));
    QCOMPARE(app_->search()->draft()->opponent(), "bernd");
}

void TestSearch::quickFiltersOnThePhone()
{
    site_->addMonths(1, 20);
    app_->resize({375, 812});
    search();
    // One line, so that the list keeps the space
    QQuickItem *filters = app_->item("QuickFilters");
    QVERIFY(filters->height() <= 50);
    QVERIFY(list()->height() > 500);
    QCOMPARE(AppWindow::area(option("Sieg")).top(), AppWindow::area(option("Täglich")).top());
    QVERIFY(AppWindow::area(option("Täglich")).left() > 375);

    static QPointingDevice *finger = QTest::createTouchDevice();
    const QPoint start = AppWindow::center(option("Remis"));
    const auto left = [this] { return AppWindow::area(option("Blitz")).left(); };
    const QQuickItem *line = option("Blitz");
    while (line && !line->inherits("QQuickFlickable"))
        line = line->parentItem();
    QVERIFY(line);
    // On a slow computer the finger is slow as well, and then the line stops where the finger does.
    for (int swipe = 0; swipe < 3 && left() >= 375 - 50; ++swipe) {
        const double leftBefore = left();
        QTest::touchEvent(app_->window(), finger).press(0, start);
        for (int step = 1; step <= 10; ++step) {
            QTest::qWait(10);
            QTest::touchEvent(app_->window(), finger).move(0, start - QPoint(20 * step, 0));
        }
        QTest::touchEvent(app_->window(), finger).release(0, start - QPoint(200, 0));
        QCOMPARE(app_->search()->filterCount(), 0); // Swiping does not choose anything.
        QVERIFY2(left() < leftBefore - 100, qPrintable(QStringLiteral("%1 -> %2").arg(leftBefore).arg(left())));
        // It goes on moving for a while. A tap would only stop it. The place alone does not tell: on a slow computer it
        // may stay the same for longer than any fixed time.
        WAIT_FOR(!line->property("moving").toBool());
    }
    QVERIFY2(left() < 375 - 50, QByteArray::number(left()));
    for (const QString name : {"Bullet", "Blitz", "Schnellschach"}) {
        const QPoint place = AppWindow::center(option(name));
        if (place.x() < 30 || place.x() > 340)
            continue;
        QTest::touchEvent(app_->window(), finger).press(0, place);
        QTest::touchEvent(app_->window(), finger).release(0, place);
        break;
    }
    QCOMPARE(app_->search()->filterCount(), 1);
}

void TestSearch::quickFiltersWithLittleSpace_data()
{
    QTest::addColumn<QSize>("size");
    QTest::addColumn<int>("textSize");
    QTest::newRow("lying phone") << QSize(812, 375) << 100;
    QTest::newRow("large text") << QSize(375, 812) << 200;
}

void TestSearch::quickFiltersWithLittleSpace()
{
    QFETCH(QSize, size);
    QFETCH(int, textSize);
    site_->addMonths(3, 20);
    site_->archive.special["/pub/player/testplayer/games/2020/04"] = {.hangs = true};
    app_->appearance()->setTextSize(textSize);
    app_->resize(size);
    app_->loader()->loadText("testplayer");
    WAIT_FOR_VALUE(rows(), 20);
    app_->window()->grabWindow();
    QVERIFY(app_->item("QuickFilters")->height() < size.height() * 0.2);
    // The progress stays in view although the text about it is at the end of the list.
    QVERIFY(app_->item("ProgressLine"));
    QMetaObject::invokeMethod(list(), "positionViewAtEnd");
    app_->window()->grabWindow();
    // The filters leave the space to the games.
    QQuickItem *filters = app_->item("QuickFilters");
    QVERIFY(!filters || AppWindow::area(filters).bottom() <= AppWindow::area(list()).top());
    QVERIFY(app_->item("ProgressLine"));
    app_->appearance()->setTextSize(100);
}

void TestSearch::filterProblems()
{
    site_->addMonths(3);
    search();
    FilterDraft *draft = app_->search()->draft();
    draft->setFrom("31.2.2020");
    QVERIFY(!app_->search()->applyFilter());
    QVERIFY(draft->problem().contains("kein Datum"));
    draft->setFrom("1.5.2020");
    QVERIFY(draft->problem().isEmpty());
    draft->setTo("2020-04-01");
    QVERIFY(!app_->search()->applyFilter());
    QVERIFY(draft->problem().contains("endet vor"));
    draft->setTo({});
    QVERIFY(app_->search()->applyFilter());
    waitForSearch();
    QCOMPARE(app_->search()->filters(), QStringList{"ab 01.05.2020"});
    QCOMPARE(rows(), 1);
}

void TestSearch::lastDays()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    site_->archive.add({.id = 2, .end = now.addDays(-3)});
    site_->archive.add({.id = 1, .end = now.addDays(-200)});
    search();
    app_->click(app_->item("FilterButton"));
    WAIT_FOR(text("30 Tage"));
    press("30 Tage");
    press("Anwenden");
    waitForSearch();
    QCOMPARE(rows(), 1);
}

void TestSearch::nothingMatches()
{
    site_->addMonths(14);
    app_->search()->draft()->setOpponent("nobody");
    QVERIFY(app_->search()->applyFilter());
    search();
    QVERIFY(text("Noch kein Treffer"));
    press("Weiter suchen");
    waitForSearch();
    QVERIFY(text("Keine Treffer"));
    press("Filter zurücksetzen");
    waitForSearch();
    QVERIFY(rows() > 0);
}

void TestSearch::openGameAndGoBack()
{
    site_->addMonths(1, 60);
    site_->archive.months["2020/05"][40].white = "Opponent_x";
    site_->archive.months["2020/05"][40].black = "TestPlayer";
    app_->search()->draft()->toggle(3, GameSummary::Rated);
    QVERIFY(app_->search()->applyFilter());
    search();
    QMetaObject::invokeMethod(list(), "positionViewAtIndex", Q_ARG(int, 40), Q_ARG(int, 1));
    const double position = list()->property("contentY").toDouble();
    QVERIFY(position > 0);
    press("Opponent_x (1500)");
    WAIT_FOR_VALUE(view(), "analysis");
    QCOMPARE(app_->session()->white().name, "Opponent_x");
    QVERIFY(flipped()); // TestPlayer has Black
    press("Zurück zur Partieliste");
    QCOMPARE(view(), "load");
    app_->window()->grabWindow();
    QCOMPARE(list()->property("contentY").toDouble(), position);
    QVERIFY(text("Gewertet"));

    press("Opponent_0_41 (1400)");
    WAIT_FOR_VALUE(view(), "analysis");
    QVERIFY(!flipped());
}

void TestSearch::goingBackEndsAtTheBoard()
{
    site_->addMonths(1);
    search();
    app_->click(app_->item("SearchResult"));
    WAIT_FOR_VALUE(view(), "analysis");
    const auto back = [this] { QTest::keyClick(app_->window(), Qt::Key_Back); };
    back();
    QVERIFY(app_->item("SearchPage"));
    back();
    QVERIFY(!app_->item("SearchPage"));
    QVERIFY(app_->item("LoadPage"));
    back();
    QCOMPARE(view(), "analysis");
    QVERIFY(!app_->window()->property("canGoBack").toBool()); // The next one leaves the app.
}

void TestSearch::boardTurnsBackForOtherGames()
{
    site_->archive.add({.white = "Opponent_1", .black = "TestPlayer"});
    search();
    app_->click(app_->item("SearchResult"));
    WAIT_FOR(flipped());
    app_->load("1. e4 e5 1-0");
    QVERIFY(!flipped());
    // What the user has chosen stays.
    QTest::keyClick(app_->window(), Qt::Key_F);
    app_->load("1. d4 d5 1-0");
    QVERIFY(flipped());
}

void TestSearch::unsavedMovesAreAskedAbout()
{
    site_->archive.add({.white = "Opponent_1", .black = "TestPlayer"});
    app_->drag("e2", "e4");
    search();
    app_->click(app_->item("SearchResult"));
    WAIT_FOR(text("Verwerfen"));
    press("Abbrechen");
    WAIT_FOR(!text("Verwerfen"));
    QCOMPARE(view(), "load");
    QCOMPARE(app_->session()->currentNode(), 1);
    QVERIFY(!flipped());
    app_->click(app_->item("SearchResult"));
    WAIT_FOR(text("Verwerfen"));
    press("Verwerfen");
    WAIT_FOR_VALUE(view(), "analysis");
    QVERIFY(flipped());
}

void TestSearch::newGameStopsTheRequest()
{
    app_->loader()->loadText(kLink);
    QVERIFY(app_->loader()->isBusy());
    app_->session()->newGame();
    QVERIFY(!app_->loader()->isBusy());
    QTest::qWait(30);
    QCOMPARE(app_->loader()->error(), "");
    QCOMPARE(view(), "analysis");
}

void TestSearch::failures_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<TestResponse>("answer");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("button");
    const TestResponse missing{404, R"({"code":0,"message":"User not found."})"};
    QTest::newRow("not found") << "nobody" << missing << "Spieler nicht gefunden" << "Anderen Namen eingeben";
    QTest::newRow("closed") << "testplayer" << TestResponse{410} << "Konto geschlossen" << "Anderen Namen eingeben";
    QTest::newRow("failure") << "testplayer" << TestResponse{503} << "Chess.com hat ein Problem" << "Erneut versuchen";
    QTest::newRow("too many requests") << "testplayer" << TestResponse{429, {}, {"Retry-After: 3600"}} << "Zu viele Anfragen" << "Erneut versuchen";
    QTest::newRow("no connection") << "testplayer" << TestResponse{.status = 0} << "Keine Verbindung" << "Erneut versuchen";
}

void TestSearch::failures()
{
    QFETCH(QString, name);
    QFETCH(TestResponse, answer);
    QFETCH(QString, title);
    QFETCH(QString, button);
    site_->addMonths(1);
    if (answer.status == 0)
        site_->server.stop();
    else
        site_->archive.special[kArchives] = answer;
    search(name);
    QVERIFY2(text(title), qPrintable(app_->search()->emptyTitle()));
    QVERIFY(text(app_->search()->error()));
    QVERIFY(app_->search()->recentPlayers().isEmpty());
    site_->archive.special.clear();
    if (answer.status == 0)
        site_->server.start();
    press(button);
    if (app_->search()->isWrongName()) {
        QVERIFY(!app_->item("SearchPage"));
        QVERIFY(text("Laden"));
    } else {
        // Chess.com still refuses for an hour.
        if (answer.status == 429)
            WAIT_FOR(app_->search()->hasFailed());
        else
            WAIT_FOR_VALUE(rows(), 1);
    }
}

void TestSearch::failureInTheMiddle()
{
    site_->addMonths(3);
    site_->archive.special["/pub/player/testplayer/games/2020/04"] = {500};
    search();
    QCOMPARE(rows(), 1);
    QVERIFY(text(app_->search()->error()));
    site_->archive.special.clear();
    press("Erneut versuchen");
    WAIT_FOR_VALUE(rows(), 3);
}

void TestSearch::waitsWhenAskedTo()
{
    site_->addMonths(1);
    site_->archive.special[kArchives] = {429, {}, {"Retry-After: 60"}};
    app_->loader()->loadText("testplayer");
    WAIT_FOR(!app_->loader()->waitText().isEmpty());
    QVERIFY2(app_->loader()->waitText().contains("in 0:5") || app_->loader()->waitText().contains("in 1:00"),
             qPrintable(app_->loader()->waitText()));
    const QString before = app_->loader()->waitText();
    QVERIFY(text(before));
    WAIT_FOR(app_->loader()->waitText() != before); // counts down
    press("Abbrechen");
    QVERIFY(!app_->search()->isLoading());
    QVERIFY(text("Suche angehalten"));
}

void TestSearch::offline()
{
    site_->addMonths(2);
    search();
    site_->server.stop();
    search();
    QCOMPARE(rows(), 2);
    QVERIFY(text("Chess.com ist nicht erreichbar. Du siehst gespeicherte Partien, neuere können fehlen."));
    app_->click(app_->item("SearchResult"));
    WAIT_FOR_VALUE(view(), "analysis");
}

void TestSearch::skippedMonths()
{
    site_->addMonths(3);
    site_->archive.special["/pub/player/testplayer/games/2020/04"] = {200, "{"};
    search();
    QCOMPARE(rows(), 2);
    QVERIFY(app_->search()->notice().contains("Monate: 1"));
    QVERIFY(text(app_->search()->notice()));
}

void TestSearch::runningGameIsRefused()
{
    site_->archive.liveInfo["1000"] = {{"id", 1000}, {"isFinished", false}, {"type", "chess"},
                                       {"pgnHeaders", QJsonObject{{"White", "TestPlayer"}, {"Black", "Opponent_1"}}}};
    app_->load(kLink);
    QCOMPARE(view(), "load");
    QVERIFY(app_->loader()->error().contains("läuft noch"));
    QVERIFY(text(app_->loader()->error()));
    app_->load("[Site \"Chess.com\"]\n\n1. e4 e5 *\n\n[Site \"Chess.com\"]\n\n1. d4 d5 1-0");
    QCOMPARE(view(), "analysis");
    QVERIFY(app_->loader()->notice().contains("Laufende Partien"));
}

void TestSearch::linkAsksForTheName()
{
    site_->archive.add({.white = "Opponent_1", .black = "TestPlayer"});
    site_->archive.special["/callback/live/game/1000"] = {500};
    app_->load(kLink);
    QCOMPARE(view(), "load");
    QVERIFY(text("Wer hat mitgespielt?"));
    const auto type = [this](const char *name) {
        QTest::keyClick(app_->window(), Qt::Key_A, Qt::ControlModifier);
        for (const char *key = name; *key; ++key)
            QTest::keyClick(app_->window(), *key);
        QTest::keyClick(app_->window(), Qt::Key_Return);
    };
    type("a b");
    QVERIFY(text(app_->loader()->error()));
    // A wrong name does not end the question.
    type("nobody");
    WAIT_FOR(app_->loader()->error().contains("nicht. Prüfe die Schreibweise"));
    QVERIFY(text("Wer hat mitgespielt?"));
    QVERIFY(text(app_->loader()->error()));
    type("testplayer");
    WAIT_FOR_VALUE(view(), "analysis");
    QVERIFY(flipped());
    QVERIFY(!app_->loader()->isFromSearch());
}

void TestSearch::linkCanBeCancelled()
{
    site_->archive.special["/callback/live/game/1000"] = {.hangs = true};
    app_->window()->setProperty("view", "load");
    app_->loader()->loadText(kLink);
    QVERIFY(text("Partie wird gesucht …"));
    press("Abbrechen");
    QVERIFY(text("Laden"));
    site_->archive.special["/callback/live/game/1000"] = {500};
    app_->load(kLink);
    QTest::keyClick(app_->window(), Qt::Key_Escape);
    QVERIFY(!text("Wer hat mitgespielt?"));
    QCOMPARE(view(), "load");
}

void TestSearch::changesPlayerWhileLoading()
{
    site_->addMonths(3);
    site_->archive.special["/pub/player/testplayer/games/2020/04"] = {.hangs = true};
    site_->archive.special["/pub/player/other/games/archives"] =
        {200, R"({"archives":["https://api.chess.com/pub/player/other/games/2020/05"]})"};
    site_->archive.special["/pub/player/other/games/2020/05"] =
        {200, FakeArchive::monthJson({{.id = 7, .white = "Other", .black = "Clara"}})};
    app_->loader()->loadText("testplayer");
    WAIT_FOR_VALUE(rows(), 1);
    search("other");
    QCOMPARE(rows(), 1);
    QVERIFY(text("Partien von other"));
    QVERIFY(text("Clara (1400)"));
    QVERIFY(!text("Opponent_0_0 (1400)"));
}

void TestSearch::recentPlayers()
{
    const auto month = QStringLiteral("https://api.chess.com/pub/player/%1/games/2020/05");
    for (const QString name : {"eins", "zwei", "drei", "vier", "fuenf", "sechs"}) {
        const QString folder = "/pub/player/" + name + "/games/";
        site_->archive.special[folder + "archives"] =
            {200, QJsonDocument(QJsonObject{{"archives", QJsonArray{month.arg(name)}}}).toJson()};
        site_->archive.special[folder + "2020/05"] = {200, FakeArchive::monthJson({{.white = name}})};
        search(name);
    }
    search("zwei");
    search("nobody"); // Mistyped names are not kept.
    const QStringList expected{"zwei", "sechs", "fuenf", "vier", "drei"};
    QCOMPARE(app_->search()->recentPlayers(), expected);
    QTest::keyClick(app_->window(), Qt::Key_L, Qt::ControlModifier);
    press("sechs aus der Liste entfernen");
    QCOMPARE(app_->search()->recentPlayers(), (QStringList{"zwei", "fuenf", "vier", "drei"}));
    {
        AppWindow restarted(site_->settings());
        QCOMPARE(restarted.search()->recentPlayers(), (QStringList{"zwei", "fuenf", "vier", "drei"}));
    }
    press("vier");
    WAIT_FOR_VALUE(app_->search()->player(), "vier");
}

void TestSearch::keyboard()
{
    site_->addMonths(1, 40);
    app_->window()->setProperty("view", "load");
    search();
    QVERIFY(list()->hasActiveFocus());
    QTest::keyClick(app_->window(), Qt::Key_Down);
    QTest::keyClick(app_->window(), Qt::Key_Down);
    QCOMPARE(list()->property("currentIndex").toInt(), 2);
    app_->window()->grabWindow();
    QVERIFY(list()->property("currentItem").value<QQuickItem *>()->property("focused").toBool());
    QTest::keyClick(app_->window(), Qt::Key_PageDown);
    QVERIFY(list()->property("currentIndex").toInt() > 4);
    QTest::keyClick(app_->window(), Qt::Key_PageUp);
    QCOMPARE(list()->property("currentIndex").toInt(), 2);
    QTest::keyClick(app_->window(), Qt::Key_Return);
    WAIT_FOR_VALUE(view(), "analysis");
    QCOMPARE(app_->session()->black().name, "Opponent_0_2");
    QTest::keyClick(app_->window(), Qt::Key_G, Qt::ControlModifier);
    QVERIFY(list()->hasActiveFocus());
    QCOMPARE(list()->property("currentIndex").toInt(), 2);
    // The list is a single stop for the tab key.
    QTest::keyClick(app_->window(), Qt::Key_Tab);
    QVERIFY(!list()->hasActiveFocus());
    QTest::keyClick(app_->window(), Qt::Key_Backtab);
    QVERIFY(list()->hasActiveFocus());
}

void TestSearch::touch()
{
    site_->addMonths(1, 40);
    app_->resize({375, 812});
    search();
    static QPointingDevice *finger = QTest::createTouchDevice();
    const QPoint start = AppWindow::center(list());
    QTest::touchEvent(app_->window(), finger).press(0, start);
    for (int step = 1; step <= 10; ++step) {
        QTest::qWait(10);
        QTest::touchEvent(app_->window(), finger).move(0, start - QPoint(0, 20 * step));
    }
    QTest::touchEvent(app_->window(), finger).release(0, start - QPoint(0, 200));
    // The list goes on moving for a while. A tap would only stop it.
    double before = -1;
    for (int still = 0; still < 5; QTest::qWait(10)) {
        const double now = list()->property("contentY").toDouble();
        still = now == before && !list()->property("moving").toBool() ? still + 1 : 0;
        before = now;
    }
    QCOMPARE(view(), "load"); // Scrolling does not open anything.
    QVERIFY(before > 50);
    QMetaObject::invokeMethod(list(), "positionViewAtIndex", Q_ARG(int, 20), Q_ARG(int, 1));
    app_->window()->grabWindow();
    QQuickItem *result = nullptr;
    QMetaObject::invokeMethod(list(), "itemAtIndex", Q_RETURN_ARG(QQuickItem *, result), Q_ARG(int, 20));
    QVERIFY(result);
    const QPoint row = AppWindow::center(result);
    QTest::touchEvent(app_->window(), finger).press(0, row);
    QTest::touchEvent(app_->window(), finger).release(0, row);
    WAIT_FOR_VALUE(view(), "analysis");
    // The navigation at the bottom leads back.
    press("Partieliste");
    QVERIFY(app_->item("SearchPage"));
}

void TestSearch::rotationKeepsPositionAndFilter()
{
    site_->addMonths(1, 60);
    app_->resize({375, 812});
    app_->search()->draft()->toggle(1, GameSummary::White);
    QVERIFY(app_->search()->applyFilter());
    search();
    QMetaObject::invokeMethod(list(), "positionViewAtIndex", Q_ARG(int, 30), Q_ARG(int, 0));
    app_->resize({812, 375});
    QVERIFY(app_->item("SearchPage"));
    QCOMPARE(app_->search()->filters(), QStringList{"Weiß"});
    int top = -1;
    QVERIFY(QMetaObject::invokeMethod(list(), "indexAt", Q_RETURN_ARG(int, top), Q_ARG(double, 10),
                                      Q_ARG(double, list()->property("contentY").toDouble() + 60)));
    QVERIFY2(top > 20 && top < 40, QByteArray::number(top));
}

void TestSearch::largeHistoryStaysFast()
{
    site_->addMonths(12, 2500);
    search();
    while (app_->search()->canLoadMore()) {
        app_->search()->loadMore();
        waitForSearch();
    }
    QCOMPARE(rows(), 30'000);
    app_->window()->grabWindow();
    QVERIFY(list()->property("contentItem").value<QQuickItem *>()->childItems().size() < 60);
    QElapsedTimer timer;
    timer.start();
    for (int step = 0; step < 100; ++step) {
        QMetaObject::invokeMethod(list(), "positionViewAtIndex", Q_ARG(int, step * 299), Q_ARG(int, 0));
        app_->window()->contentItem()->polish();
        QCoreApplication::processEvents();
    }
    qInfo("100 jumps through 30000 rows: %lld ms", timer.elapsed());
    QVERIFY(timer.elapsed() < 5000);
}

void TestSearch::sheetAvoidsTheSystemAreas()
{
    site_->addMonths(1);
    app_->resize({375, 812});
    QQmlProperty margins(app_->window(), "SafeArea.additionalMargins", qmlContext(app_->window()));
    margins.write(QVariant::fromValue(QMarginsF(0, 47, 0, 34)));
    search();
    app_->click(app_->item("FilterButton"));
    WAIT_FOR(text("Anwenden"));
    QVERIFY(AppWindow::area(text("Anwenden")).bottom() <= 812 - 34);
    app_->window()->setProperty("keyboardHeight", 300);
    QVERIFY(AppWindow::area(text("Anwenden")).bottom() <= 812 - 300);
    QVERIFY(AppWindow::area(text("Partien filtern")).top() >= 47);
}

void TestSearch::fileNeverSearches()
{
    QTemporaryDir folder;
    QFile file(folder.filePath("name.txt"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("testplayer");
    file.close();
    app_->loadFile(QUrl::fromLocalFile(file.fileName()));
    QVERIFY(app_->loader()->error().contains("weder PGN noch FEN"));
    QVERIFY(site_->server.requests.isEmpty());
}

void TestSearch::quittingWhileWaiting()
{
    site_->archive.special[kArchives] = {429, {}, {"Retry-After: 60"}};
    app_->loader()->loadText("testplayer");
    WAIT_FOR(!app_->loader()->waitText().isEmpty());
    // While the loader is taken apart, nothing may call it any more.
    int calls = 0;
    connect(app_->loader(), &GameLoader::waitTextChanged, this, [&calls] { ++calls; });
    app_.reset();
    QCOMPARE(calls, 0);
    app_ = std::make_unique<AppWindow>(site_->settings());
}

void TestSearch::newInputReplacesTheChoice()
{
    site_->addMonths(1);
    app_->load("1. e4 *\n\n1. d4 *");
    QVERIFY(text("Welche Partie? (2)"));
    search();
    QVERIFY(text("Partien von testplayer") || text("Partien von TestPlayer"));
    app_->load("1. e4 *\n\n1. d4 *");
    site_->archive.special["/callback/live/game/1000"] = {500};
    app_->load(kLink);
    QVERIFY(text("Wer hat mitgespielt?"));
}

void TestSearch::linkIsShownEverywhere()
{
    site_->addMonths(1);
    search();
    site_->archive.special["/callback/live/game/1000"] = {.hangs = true};
    QGuiApplication::clipboard()->setText(kLink);
    for (const char *place : {"analysis", "load", "appearance"}) {
        app_->window()->setProperty("view", place);
        QTest::keyClick(app_->window(), Qt::Key_V, Qt::ControlModifier);
        QVERIFY2(text("Partie wird gesucht …"), place);
        press("Abbrechen");
        QVERIFY2(!app_->loader()->isBusy(), place);
        QVERIFY2(!text("Partie wird gesucht …"), place);
    }
}

void TestSearch::droppedLink()
{
    site_->archive.special["/callback/live/game/1000"] = {.hangs = true};
    QMimeData data;
    data.setUrls({QUrl(kLink)});
    QDragEnterEvent enter(QPointF(500, 400), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(app_->window(), &enter);
    QDropEvent drop(QPointF(500, 400), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(app_->window(), &drop);
    QCOMPARE(app_->loader()->error(), "");
    WAIT_FOR(site_->server.paths().contains("/callback/live/game/1000"));
}

void TestSearch::forgottenPlayerStaysForgotten()
{
    site_->addMonths(10, 30);
    search();
    const QString name = app_->search()->recentPlayers().value(0);
    app_->search()->forgetPlayer(name);
    app_->search()->loadMore();
    waitForSearch();
    QCOMPARE(app_->search()->recentPlayers(), QStringList());
    search(name);
    QCOMPARE(app_->search()->recentPlayers(), QStringList{name});
}

void TestSearch::arrivingGameClosesTheFilter()
{
    site_->archive.add({.end = QDateTime::currentDateTimeUtc()});
    search();
    app_->loader()->loadSearchResult(0);
    QMetaObject::invokeMethod(app_->item("SearchPage"), "openFilter");
    WAIT_FOR_VALUE(view(), "analysis");
    WAIT_FOR(!text("Anwenden"));
    // The shortcuts work again.
    QTest::keyClick(app_->window(), Qt::Key_Right);
    QCOMPARE(app_->session()->currentNode(), 1);
}

void TestSearch::listIsNotShownTwice()
{
    site_->addMonths(1);
    search();
    app_->click(app_->item("SearchResult"));
    WAIT_FOR_VALUE(view(), "analysis");
    app_->window()->setProperty("view", "load"); // as the navigation does
    for (const char *expected : {"load", "analysis"}) {
        QTest::keyClick(app_->window(), Qt::Key_Escape);
        QCOMPARE(view(), expected);
    }
    QVERIFY(!app_->window()->property("canGoBack").toBool());
}

void TestSearch::newGameIsNotReplacedByTheRequest()
{
    site_->archive.add({.end = QDateTime::currentDateTimeUtc()});
    search();
    app_->drag("e2", "e4");
    app_->loader()->loadSearchResult(0);
    app_->session()->newGame();
    QVERIFY(!app_->loader()->isBusy());
    WAIT_FOR(text("Verwerfen"));
    QTest::qWait(50);
    press("Verwerfen");
    WAIT_FOR(!text("Verwerfen"));
    QCOMPARE(app_->session()->moves()->rowCount(), 0);
}

void TestSearch::cancelledGameLeavesNothingBehind()
{
    site_->archive.add({.white = "Opponent_1", .black = "TestPlayer"});
    app_->drag("e2", "e4");
    search();
    app_->click(app_->item("SearchResult"));
    WAIT_FOR(text("Verwerfen"));
    press("Abbrechen");
    WAIT_FOR(!text("Verwerfen"));
    app_->startOver();
    QVERIFY(!app_->loader()->isFromSearch());
    QVERIFY(!flipped());
}

void TestSearch::failedRowShowsTheReason()
{
    site_->archive.add({.pgn = "1. e4 Ke7 *"});
    search();
    app_->click(app_->item("SearchResult"));
    app_->waitForLoader();
    QVERIFY(app_->loader()->error().contains("Ke7"));
    QVERIFY(app_->item("SearchPage"));
    QVERIFY(text(app_->loader()->error()));
}

void TestSearch::rowTellsThatItLoads()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    site_->archive.add({.end = now});
    search();
    site_->archive.special["/pub/player/testplayer/games/" + now.toString(u"yyyy/MM")] = {.hangs = true};
    app_->click(app_->item("SearchResult"));
    QVERIFY(text("Partie wird geladen …"));
    press("Abbrechen");
    QVERIFY(!text("Partie wird geladen …"));
}

void TestSearch::timeControls_data()
{
    QTest::addColumn<int>("base");
    QTest::addColumn<int>("increment");
    QTest::addColumn<int>("perMove");
    QTest::addColumn<QString>("expected");
    QTest::newRow("minutes") << 600 << 0 << 0 << "10 min";
    QTest::newRow("increment") << 180 << 2 << 0 << "3+2";
    QTest::newRow("half a minute more") << 90 << 1 << 0 << "1,5+1";
    QTest::newRow("seconds") << 30 << 0 << 0 << "30 s";
    QTest::newRow("seconds with increment") << 20 << 1 << 0 << "20 s + 1 s";
    QTest::newRow("a day") << 0 << 0 << 86400 << "1 Tag pro Zug";
    QTest::newRow("days") << 0 << 0 << 259200 << "3 Tage pro Zug";
}

void TestSearch::timeControls()
{
    QFETCH(int, base);
    QFETCH(int, increment);
    QFETCH(int, perMove);
    GameSummary game;
    game.timeControl = {base, increment, perMove};
    QTEST(timeControlText(game), "expected");
}

void TestSearch::fitsEveryWindow_data()
{
    QTest::addColumn<QSize>("size");
    QTest::addColumn<int>("textSize");
    // The narrowest window of every arrangement, and those where the hints scroll with the list
    for (const QSize size : {QSize(1121, 768), QSize(981, 700), QSize(360, 800), QSize(360, 640), QSize(800, 360)})
        QTest::addRow("%dx%d", size.width(), size.height()) << size << 100;
    for (const QSize size : {QSize(1360, 860), QSize(360, 640), QSize(800, 360)})
        QTest::addRow("%dx%d large text", size.width(), size.height()) << size << 200;
}

// Every state in every window, also with a font as wide as on some systems
void TestSearch::fitsEveryWindow()
{
    QFETCH(QSize, size);
    QFETCH(int, textSize);
    const QFont font = QGuiApplication::font();
    const QFont wide = wideFont();
    QGuiApplication::setFont(wide);
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    app_->appearance()->setTextSize(textSize);
    app_->resize(size);

    const auto check = [&](const char *state) {
        QTest::qWait(1);
        app_->window()->grabWindow();
        QList<QQuickItem *> open{app_->window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeLast();
            if (!item->isVisible())
                continue;
            // This line is swiped sideways. Its frame has to fit.
            const bool swiped = item->property("oneLine").toBool();
            if (!swiped)
                open += item->childItems();
            const QString text = swiped ? "quick filters" : item->property("text").toString();
            if (text.isEmpty())
                continue;
            const QByteArray where = QByteArray(state) + ": " + text.toUtf8();
            const QRectF area = AppWindow::area(item);
            QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1, where);
            // Text fields scroll their content.
            // Next to the board, only the names of the players may be shortened.
            QVERIFY2(!item->property("truncated").toBool() || view() == "analysis", where + ", " + describeWidth(item));
            if (const QVariant width = item->property("contentWidth"); width.isValid() && !item->inherits("QQuickTextInput"))
                QVERIFY2(width.toDouble() <= item->width() + 1, where + ", " + describeWidth(item));
            if (item->inherits("QQuickAbstractButton"))
                QVERIFY2(item->height() >= 32 && item->width() >= 32, where);
        }
    };

    for (const char *result : {"win", "agreed", "timeout"}) {
        site_->archive.add({.black = "A_Very_Long_Name_With_25_C", .whiteResult = result,
                            .blackResult = qstrcmp(result, "win") ? qstrcmp(result, "agreed") ? "win" : "agreed" : "checkmated",
                            .timeClass = "daily", .timeControl = "1/259200", .rated = false});
    }
    site_->archive.add({.rules = "kingofthehill"});
    site_->archive.months["2020/04"] = {};
    site_->archive.special["/pub/player/testplayer/games/2020/04"] = {200, "{"};
    search();
    check("results");
    // At least one game is in view, apart from the page scrolling with the hints.
    QVERIFY2(list()->height() >= 100, QByteArray::number(list()->height()));

    FilterDraft *draft = app_->search()->draft();
    draft->setOpponent("a_very");
    for (const auto &[group, flag] : {std::pair(0, 1), std::pair(0, 2), std::pair(0, 4), std::pair(1, 1), std::pair(2, 16), std::pair(3, 2)})
        draft->toggle(group, flag);
    draft->setFrom("1.1.2019");
    QVERIFY(app_->search()->applyFilter());
    waitForSearch();
    QCOMPARE(rows(), 3);
    check("filtered");
    QTest::keyClick(app_->window(), Qt::Key_F, Qt::ControlModifier);
    WAIT_FOR(app_->itemWithText("Anwenden"));
    WAIT_FOR_VALUE(app_->itemWithText("Anwenden")->opacity(), 1);
    check("sheet");
    QVERIFY(QRectF({}, QSizeF(size)).contains(AppWindow::area(app_->itemWithText("Anwenden"))));
    QTest::keyClick(app_->window(), Qt::Key_Escape);
    WAIT_FOR(!app_->itemWithText("Anwenden"));
    app_->search()->clearFilter();

    search("nobody");
    check("not found");
    site_->archive.special["/callback/live/game/5"] = {500};
    app_->load("https://www.chess.com/game/live/5");
    app_->loader()->submitUsername("nobody");
    app_->waitForLoader();
    check("question");
    app_->loader()->cancel();
    QTest::keyClick(app_->window(), Qt::Key_L, Qt::ControlModifier);
    check("input");

    search();
    app_->loader()->loadSearchResult(0);
    WAIT_FOR_VALUE(view(), "analysis");
    check("analysis");
    site_->archive.special["/callback/live/game/6"] = {.hangs = true};
    app_->loader()->loadText("https://www.chess.com/game/live/6");
    check("fetching");
    const QRectF notice = AppWindow::area(app_->item("LoadingNotice"));
    QVERIFY(QRectF({}, QSizeF(size)).contains(notice));
    QVERIFY(!notice.intersects(AppWindow::area(app_->item("BoardView"))));
    app_->loader()->cancel();
    app_->window()->grabWindow();
    // The way back is always there, in the panel or in the navigation.
    QVERIFY(app_->itemWithText("Zurück zur Partieliste") || app_->itemWithText("Partieliste"));
    QVERIFY(app_->item("MoveList")->height() >= 24);
}

int main(int argc, char **argv)
{
    // Far from UTC, so that a confusion of both is noticed. Windows ignores this.
    qputenv("TZ", "Pacific/Kiritimati");
    return runAppTest<TestSearch>(argc, argv);
}
#include "tst_search.moc"
