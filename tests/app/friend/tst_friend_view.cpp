// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/direct_rooms.h"
#include "friend/direct/stun_setting.h"
#include "friend/friend_game_archive.h"
#include "friend_window.h"
#include "link_network.h"
#include "tests/app/wide_font.h"

#include <QQmlContext>
#include <QQmlProperty>
#include <QScopeGuard>

using namespace std::chrono_literals;

// Every view of a game against a friend in every size of the window: nothing is cut off, everything can be reached.
class TestFriendView : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QSettings().clear();
        friends_ = std::make_unique<TwoFriends>();
    }
    void cleanup()
    {
        const QStringList errors = friends_->errors();
        friends_.reset();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    }

    void everyStateInEverySize_data();
    void everyStateInEverySize();
    void noticeWithHighLines_data();
    void noticeWithHighLines();
    void playingArrangement_data();
    void playingArrangement();
    void rotationKeepsTheGame();
    void keyboardReachesEverything();
    void ownTimeControl();
    void connectionSettings();
    void settingsOfAnotherWay();
    void navigationDuringAGame();
    void backGestureLeavesAsLittleAsPossible();
    void drawingDuringAGame();

private:
    FriendWindow &anna() { return *friends_->anna; }
    FriendWindow &ben() { return *friends_->ben; }
    void pass(room::milliseconds duration = {}) { friends_->pass(duration); }
    // Brings one of the windows into this state and returns it.
    FriendWindow &enter(const QString &state);
    // The same with the texts that the app really uses, which are longer
    FriendWindow &enterDirectly(const QString &state);

    LinkNetwork network_;
    std::unique_ptr<TwoFriends> friends_;
};

namespace {

QList<QQuickItem *> visibleItems(QQuickItem *root)
{
    QList<QQuickItem *> found;
    QList<QQuickItem *> open{root};
    while (!open.isEmpty()) {
        QQuickItem *item = open.takeLast();
        if (!item->isVisible())
            continue;
        found << item;
        open += item->childItems();
    }
    return found;
}

// Whether the item is on a page that scrolls, so that it may be below the lower edge
bool scrolls(QQuickItem *item)
{
    for (; item; item = item->parentItem()) {
        if (item->inherits("QQuickFlickable"))
            return true;
    }
    return false;
}

QString accessibleName(QQuickItem *item)
{
    return QQmlProperty(item, QStringLiteral("Accessible.name"), qmlContext(item)).read().toString();
}

} // namespace

FriendWindow &TestFriendView::enterDirectly(const QString &state)
{
    friends_ = std::make_unique<TwoFriends>(AppWindow::withoutEngine(), [this](MemoryRooms &rooms) {
        RoomWays ways = directRooms({.createLink = [this](connections::Side) { return network_.createLink(); }});
        ways.time = std::shared_ptr<room::TimeSource>(&rooms.time, [](room::TimeSource *) { });
        return ways;
    });
    const auto until = [this](const auto &condition) {
        if (!AppWindow::waitUntil([&] { pass(); return condition(); }))
            qFatal("It does not come this far.");
    };
    if (state == "direct settings") {
        ben().window()->setProperty("view", "friendSettings");
        return ben();
    }
    friends_->createRoom(300, 3);
    until([this] { return !anna().game()->outgoing().isEmpty(); });
    anna().window()->setProperty("view", "friend");
    if (state == "direct inviting") {
        anna().game()->enter("falsch");
        return anna();
    }
    ben().game()->setName(QString(20, 'W'));
    ben().game()->enter(anna().game()->outgoing());
    until([this] { return !ben().game()->outgoing().isEmpty(); });
    if (state == "direct answering")
        return ben();
    anna().game()->enter(ben().game()->outgoing());
    until([this] { return ben().game()->state() == FriendGame::Invited; });
    ben().game()->join();
    until([this] { return ben().game()->state() == FriendGame::Playing && anna().game()->state() == FriendGame::Playing; });
    network_.hasWay = false;
    network_.cut();
    until([this] { return ben().game()->canReconnect() && !anna().game()->outgoing().isEmpty(); });
    FriendWindow &app = state == "direct inviting again" ? anna() : ben();
    app.press("Neu verbinden …");
    return app;
}

FriendWindow &TestFriendView::enter(const QString &state)
{
    network_.hasWay = true;
    if (state.startsWith("direct"))
        return enterDirectly(state);
    if (state == "question") {
        QSettings().remove("friend/keepsGames");
        ben().game()->setName("Ben");
        ben().game()->createRoom(0, 0, FriendGame::White, true);
        return ben();
    }
    if (state == "lobby") {
        ben().window()->setProperty("view", "friend");
        ben().press("Eigene");
        ben().game()->setName(QString(21, 'W'));
        ben().game()->enter("falsch");
        return ben();
    }
    if (state == "friendSettings") {
        ben().window()->setProperty("view", "friendSettings");
        return ben();
    }
    friends_->createRoom(300, 3);
    anna().window()->setProperty("view", "friend");
    if (state == "inviting")
        return anna();
    if (state == "answering") {
        friends_->rooms.time.advance(0s);
        ben().game()->enter(anna().game()->outgoing());
        return ben();
    }
    // The longest name that is possible, in wide letters
    ben().game()->setName(QString(20, 'W'));
    ben().game()->enter(anna().game()->outgoing());
    pass();
    if (state == "invited")
        return ben();
    if (state == "waiting")
        return anna();
    ben().game()->join();
    pass();
    if (state == "playing")
        return anna();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}, {"b8", "c6"}});
    if (state == "offer") {
        ben().game()->agreeToDraw();
        pass();
        return anna();
    }
    if (state == "paged back") {
        anna().session()->goTo(1);
        return anna();
    }
    if (state == "away" || state == "inviting again" || state == "interrupted" || state == "answering again") {
        friends_->rooms.reachable = false;
        friends_->rooms.cut();
        pass(1s);
        const bool isHost = state == "away" || state == "inviting again";
        FriendWindow &app = isHost ? anna() : ben();
        if (state.endsWith("again"))
            app.press("Neu verbinden …");
        return app;
    }
    if (state == "low time") {
        pass(290s);
        return anna();
    }
    ben().game()->resign();
    pass();
    return anna(); // over
}

void TestFriendView::everyStateInEverySize_data()
{
    QTest::addColumn<QString>("state");
    for (const char *state : {"lobby", "friendSettings", "inviting", "answering", "invited", "waiting", "playing", "offer", "paged back", "away",
                              "inviting again", "interrupted", "answering again", "low time", "over", "question", "direct settings",
                              "direct inviting", "direct answering", "direct inviting again", "direct answering again"})
        QTest::newRow(state) << QString::fromLatin1(state);
}

void TestFriendView::everyStateInEverySize()
{
    QFETCH(QString, state);
    const QFont font = QGuiApplication::font();
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    FriendWindow &app = enter(state);
    for (const bool wide : {false, true}) {
        QGuiApplication::setFont(wide ? wideFont() : font);
        for (const int textSize : {100, 200}) {
            app.appearance()->setTextSize(textSize);
            for (const QSize size : {QSize(1360, 860), QSize(1121, 768), QSize(1024, 768), QSize(981, 700), QSize(768, 1024), QSize(980, 768),
                                     QSize(480, 640), QSize(360, 640), QSize(375, 812), QSize(360, 800), QSize(393, 852), QSize(412, 915),
                                     QSize(800, 360), QSize(812, 375), QSize(852, 393), QSize(915, 412)}) {
                app.resize(size);
                app.window()->grabWindow();
                const QRectF window(QPointF(0, 0), QSizeF(size));
                QQuickItem *page = app.item(state.endsWith("ettings") ? "FriendSettingsPage" : "FriendPage");
                if (state == "question") // It covers the page.
                    page = app.item("QQuickPopupItem");
                QVERIFY(page);
                const QByteArray where = QStringLiteral("%1x%2, %3 %%4").arg(size.width()).arg(size.height()).arg(textSize)
                                             .arg(wide ? ", wide" : "").toUtf8();
                for (QQuickItem *item : visibleItems(app.window()->contentItem())) {
                    const QString text = item->property("text").toString();
                    if (text.isEmpty() || item->opacity() == 0)
                        continue;
                    const QByteArray what = where + ": " + text.left(40).toUtf8();
                    const QRectF area = AppWindow::area(item);
                    QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1, what);
                    // L6: no text is wider than its place, unless it says so with three dots.
                    const QVariant contentWidth = item->property("contentWidth");
                    if (contentWidth.isValid() && !item->inherits("QQuickTextEdit") && !item->inherits("QQuickTextInput"))
                        QVERIFY2(contentWidth.toDouble() <= item->width() + 1, what);
                    if (item->property("contentHeight").isValid() && item->inherits("QQuickText"))
                        QVERIFY2(item->property("contentHeight").toDouble() <= item->height() + 1 || !page->isAncestorOf(item), what);
                }
                // The time that is left is never out of sight.
                if (QQuickItem *notice = app.item("GameNotice")) {
                    QVERIFY2(AppWindow::area(app.item("PlayPage")).adjusted(-1, -1, 1, 1).contains(AppWindow::area(notice)),
                             where + ": " + QByteArray::number(AppWindow::area(notice).bottom() - AppWindow::area(app.item("PlayPage")).bottom()));
                    const QString waitsFor = app.game()->waitsFor();
                    const bool warns = notice->property("warns").toBool();
                    bool seen = false;
                    for (QQuickItem *text : visibleItems(notice)) {
                        if (!text->inherits("QQuickText") || text->opacity() == 0 || text->property("text").toString().isEmpty())
                            continue;
                        QVERIFY2(AppWindow::area(notice).adjusted(-1, -1, 1, 1).contains(AppWindow::area(text)), where);
                        seen = seen || text->property("text").toString().contains(waitsFor);
                    }
                    QVERIFY2(seen || !warns, where);
                }
                // B3 and I5: large enough, with a name, and not below the edge of the window
                for (QQuickItem *item : visibleItems(page)) {
                    const bool isButton = item->inherits("QQuickAbstractButton");
                    if (!isButton && !item->inherits("QQuickTextField"))
                        continue;
                    const QByteArray what = where + ": " + item->property("text").toString().toUtf8();
                    const bool isInMoveList = QByteArray(item->metaObject()->className()).startsWith("MoveButton");
                    if (!isInMoveList)
                        QVERIFY2(item->width() >= 43.5 && item->height() >= 43.5, what);
                    if (!isButton || item->property("text").toString().isEmpty())
                        QVERIFY2(!accessibleName(item).isEmpty(), what);
                    if (!scrolls(item))
                        QVERIFY2(window.adjusted(-1, -1, 1, 1).contains(AppWindow::area(item)), what);
                }
                // L5: the board is square and completely visible, whenever a game is on it.
                QQuickItem *board = app.item("Board");
                const bool needsBoard = app.item("PlayPage") || app.item("OverPage");
                QVERIFY2(board || !needsBoard, where);
                if (needsBoard) {
                    QVERIFY2(board->width() >= 200 && board->width() == board->height(), where + ": " + QByteArray::number(board->width()));
                    QVERIFY2(window.contains(AppWindow::area(app.item("BoardView"))), where);
                }
            }
        }
    }
    app.appearance()->setTextSize(100);
}

void TestFriendView::noticeWithHighLines_data()
{
    QTest::addColumn<QString>("state");
    for (const char *state : {"offer", "away", "interrupted"})
        QTest::newRow(state) << QString::fromLatin1(state);
}

// The lines of some fonts are higher than those of the ones here, for example with Segoe UI on Windows.
void TestFriendView::noticeWithHighLines()
{
    QFETCH(QString, state);
    FriendWindow &app = enter(state);
    app.appearance()->setTextSize(200);
    const auto restore = qScopeGuard([&app] { app.appearance()->setTextSize(100); });
    for (const QSize size : {QSize(480, 640), QSize(981, 700), QSize(360, 800), QSize(375, 812), QSize(812, 375)}) {
        app.resize(size);
        QQuickItem *page = app.item("PlayPage");
        for (QQuickItem *item : visibleItems(page)) {
            if (item->inherits("QQuickText"))
                item->setProperty("lineHeight", 1.3);
        }
        app.window()->grabWindow();
        const QByteArray where = QByteArray::number(size.width()) + 'x' + QByteArray::number(size.height());
        const QRectF area = AppWindow::area(page).adjusted(-1, -1, 1, 1);
        QQuickItem *notice = app.item("GameNotice");
        QVERIFY2(area.contains(AppWindow::area(notice)),
                 where + ": " + QByteArray::number(AppWindow::area(notice).bottom() - AppWindow::area(page).bottom()));
        for (QQuickItem *item : visibleItems(notice)) {
            if (item->inherits("QQuickAbstractButton"))
                QVERIFY2(area.contains(AppWindow::area(item)), where);
        }
    }
}

void TestFriendView::playingArrangement_data()
{
    QTest::addColumn<QSize>("size");
    QTest::addColumn<bool>("below"); // The moves are below the board.
    QTest::newRow("L1") << QSize(1360, 860) << false;
    QTest::newRow("L2") << QSize(1024, 768) << false;
    QTest::newRow("L3") << QSize(768, 1024) << true;
    QTest::newRow("D2") << QSize(480, 640) << true;
    QTest::newRow("H1") << QSize(375, 812) << true;
    QTest::newRow("H2") << QSize(812, 375) << false;
}

void TestFriendView::playingArrangement()
{
    QFETCH(QSize, size);
    QFETCH(bool, below);
    friends_->begin(300);
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().resize(size);
    const QRectF board = AppWindow::area(ben().item("Board"));
    const QRectF page = AppWindow::area(ben().item("PlayPage"));
    QVERIFY(below ? page.top() >= board.bottom() : page.left() >= board.right());
    QVERIFY(ben().shows("Anna ist am Zug"));
    QVERIFY(ben().shows("5:00"));
    // The end of the game is always one tap away, as an icon if there is no space for its name.
    QVERIFY(FriendWindow::findButton(ben().window()->contentItem(), "Aufgeben …"));
    QVERIFY(FriendWindow::findButton(ben().window()->contentItem(), "Remis anbieten"));
    if (size.width() < 480)
        QVERIFY(board.width() > size.width() - 24);
    QVERIFY(!ben().item("EvaluationBar"));
}

void TestFriendView::rotationKeepsTheGame()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().resize({375, 812});
    ben().session()->goTo(1);
    ben().resize({812, 375});
    QCOMPARE(ben().session()->currentNode(), 1);
    QCOMPARE(ben().view(), "friend");
    QVERIFY(ben().item("Board")->property("flipped").toBool());
    // Something typed stays as well.
    anna().game()->resign();
    pass();
    ben().game()->leave();
    ben().resize({375, 812});
    ben().press("3 min + 2 s");
    ben().resize({812, 375});
    QVERIFY(FriendWindow::findButton(ben().window()->contentItem(), "3 min + 2 s")->property("chosen").toBool());
}

// B4: a whole game without a mouse
void TestFriendView::keyboardReachesEverything()
{
    const auto tabTo = [](FriendWindow &app, const QString &text) {
        app.activate();
        for (int i = 0; i < 60; ++i) {
            QQuickItem *item = app.window()->activeFocusItem();
            if (item && (item->property("text").toString() == text || accessibleName(item) == text)) {
                app.window()->grabWindow();
                const QRectF area = AppWindow::area(item);
                QVERIFY2(area.top() >= 0 && area.bottom() <= app.window()->height(), qPrintable(text)); // The page has scrolled.
                return;
            }
            QTest::keyClick(app.window(), Qt::Key_Tab);
        }
        QFAIL(qPrintable("Tab does not lead to " + text));
    };
    anna().key(Qt::Key_R, Qt::ControlModifier);
    tabTo(anna(), "Dein Spitzname");
    QTest::keyClick(anna().window(), 'A');
    QTest::keyClick(anna().window(), 'n');
    tabTo(anna(), "Weiß");
    QTest::keyClick(anna().window(), Qt::Key_Space);
    tabTo(anna(), "Raum erstellen");
    QTest::keyClick(anna().window(), Qt::Key_Space);
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Inviting);
    tabTo(anna(), "Code kopieren");
    QTest::keyClick(anna().window(), Qt::Key_Space);

    ben().game()->setName("Ben");
    ben().key(Qt::Key_R, Qt::ControlModifier);
    tabTo(ben(), "Aus Zwischenablage einfügen");
    QTest::keyClick(ben().window(), Qt::Key_Space);
    pass();
    tabTo(ben(), "Beitreten");
    QTest::keyClick(ben().window(), Qt::Key_Space);
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    tabTo(anna(), "Schachbrett");
    for (const Qt::Key key : {Qt::Key_Return, Qt::Key_Up, Qt::Key_Up, Qt::Key_Return})
        QTest::keyClick(anna().window(), key);
    pass();
    QCOMPARE(ben().moves(), 1);
    tabTo(ben(), "Aufgeben …");
    QTest::keyClick(ben().window(), Qt::Key_Space);
    QTRY_VERIFY(ben().shows("Weiterspielen") && ben().itemWithText("Weiterspielen")->hasActiveFocus());
    QTest::keyClick(ben().window(), Qt::Key_Tab);
    QTest::keyClick(ben().window(), Qt::Key_Space);
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Over);
}

void TestFriendView::ownTimeControl()
{
    ben().window()->setProperty("view", "friend");
    ben().game()->setName("Ben");
    QVERIFY(!ben().item("NumberField"));
    ben().press("Eigene");
    QVERIFY(ben().item("NumberField"));
    QQuickItem *minutes = ben().window()->activeFocusItem();
    const auto type = [&](const QString &name, const char *text) {
        for (QQuickItem *item : visibleItems(ben().window()->contentItem())) {
            if (item->inherits("QQuickTextField") && accessibleName(item) == name)
                minutes = item;
        }
        minutes->forceActiveFocus();
        QMetaObject::invokeMethod(minutes, "selectAll");
        for (const char *letter = text; *letter; ++letter)
            QTest::keyClick(ben().window(), *letter);
    };
    ben().activate();
    type("Minuten für jeden", "0");
    QVERIFY(ben().shows("Möglich sind 1 bis 180 Minuten und dazu 0 bis 180 Sekunden pro Zug."));
    QVERIFY(!FriendWindow::findButton(ben().window()->contentItem(), "Raum erstellen")); // disabled
    type("Minuten für jeden", "7");
    type("Sekunden pro Zug", "12");
    ben().press("Raum erstellen");
    QCOMPARE(ben().game()->timeControl(), "7 min + 12 s");
}

// The settings of the direct connection, which the app uses
void TestFriendView::connectionSettings()
{
    const auto app = FriendWindow::create(DataFolder(), directRooms());
    QVERIFY(app->open());
    app->window()->setProperty("view", "friend");
    app->press("Mit Freund einstellen …");
    QCOMPARE(app->view(), "friendSettings");
    auto *setting = app->singleton<StunSetting>("StunSetting");
    app->window()->grabWindow();
    QQuickItem *field = app->item("DirectSettings");
    QVERIFY(field);
    for (QQuickItem *item : visibleItems(field)) {
        if (item->inherits("QQuickTextField"))
            field = item;
    }
    QCOMPARE(field->property("text").toString(), setting->standard());
    field->forceActiveFocus();
    field->setProperty("text", "nicht gut");
    QVERIFY(!FriendWindow::findButton(app->window()->contentItem(), "Übernehmen"));
    field->setProperty("text", "stun.example.org");
    app->press("Übernehmen");
    QCOMPARE(setting->server(), "stun.example.org");
    field->setProperty("text", "");
    QVERIFY(app->shows("Ohne Server klappt die Verbindung fast nur im selben WLAN."));
    app->press("Übernehmen");
    QCOMPARE(setting->server(), "");
    app->press("Zurücksetzen auf " + setting->standard());
    QCOMPARE(setting->server(), setting->standard());
    QCOMPARE(field->property("text").toString(), setting->standard());

    // Everything on the page at once
    auto *archive = app->singleton<FriendGameArchive>("FriendGameArchive");
    setting->setServer("stun.example.org");
    archive->setEnabled(true);
    app->press("Alles auf dieser Seite zurücksetzen");
    QCOMPARE(setting->server(), setting->standard());
    QCOMPARE(field->property("text").toString(), setting->standard());
    QVERIFY(!archive->isDecided());
    app->key(Qt::Key_Escape);
    QCOMPARE(app->view(), "friend");
    QCOMPARE(app->errors(), QStringList());
}

// The page shows whatever belongs to the way that the app uses.
void TestFriendView::settingsOfAnotherWay()
{
    const QTemporaryDir folder;
    QFile component(folder.filePath("OtherSettings.qml"));
    QVERIFY(component.open(QIODevice::WriteOnly));
    component.write("import QtQuick\nText { text: 'Einstellung eines anderen Weges'; function reset() { text = 'Zurückgesetzt'; } }");
    component.close();
    RoomWays ways = friends_->rooms.ways();
    ways.settings = QUrl::fromLocalFile(component.fileName());
    const auto app = FriendWindow::create(DataFolder(), ways);
    QVERIFY(app->open());
    app->window()->setProperty("view", "friendSettings");
    QVERIFY(app->shows("Einstellung eines anderen Weges"));
    QVERIFY(!app->shows("STUN-Server"));
    app->press("Alles auf dieser Seite zurücksetzen");
    QVERIFY(app->shows("Zurückgesetzt"));
    QCOMPARE(app->errors(), QStringList());
}

void TestFriendView::navigationDuringAGame()
{
    friends_->begin();
    const auto enabled = [this](const QString &text) { return ben().itemWithText(text) != nullptr; };
    QVERIFY(!enabled("Analyse"));
    QVERIFY(!enabled("Partie laden"));
    QVERIFY(enabled("Mit Freund"));
    ben().press("Aussehen");
    QCOMPARE(ben().view(), "appearance");
    // The game goes on next to the settings, and L or Escape lead back to it.
    anna().clickMove("e2", "e4");
    pass();
    QCOMPARE(ben().moves(), 1);
    QCOMPARE(ben().view(), "appearance");
    ben().key(Qt::Key_Escape);
    QCOMPARE(ben().view(), "friend");
    ben().window()->setProperty("view", "analysis");
    QCOMPARE(ben().view(), "friend");
    ben().key(Qt::Key_L);
    QCOMPARE(ben().view(), "friend");
    ben().game()->resign();
    pass();
    ben().press("Analyse");
    QCOMPARE(ben().view(), "analysis");
    QVERIFY(!ben().session()->isLive());
}

void TestFriendView::backGestureLeavesAsLittleAsPossible()
{
    friends_->begin();
    ben().resize({375, 812});
    // The key of the back gesture on Android does nothing by itself, then the system closes the window, and that asks.
    ben().key(Qt::Key_Back);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(!ben().window()->property("canGoBack").toBool());
    ben().window()->close();
    QTRY_VERIFY(ben().shows("Weiterspielen"));
    ben().key(Qt::Key_Back);
    QTRY_VERIFY(!ben().shows("Weiterspielen"));
    QVERIFY(ben().window()->isVisible());
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
}

void TestFriendView::drawingDuringAGame()
{
    friends_->begin();
    for (const QSize size : {QSize(1360, 860), QSize(375, 812)}) {
        ben().resize(size);
        ben().key(Qt::Key_Z);
        ben().window()->grabWindow();
        QVERIFY(ben().item("DrawingTools"));
        ben().drag("e7", "e5");
        QVERIFY(!ben().session()->drawing()->isEmpty());
        ben().key(Qt::Key_Z);
        ben().session()->drawing()->clear();
    }
    QCOMPARE(ben().moves(), 0);
}

int main(int argc, char **argv)
{
    return runAppTest<TestFriendView>(argc, argv);
}
#include "tst_friend_view.moc"
