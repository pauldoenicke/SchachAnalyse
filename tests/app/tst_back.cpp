// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_chesscom.h"

#include "analysis/game_analysis.h"
#include "analysis/move_preview.h"
#include "friend/friend_game.h"
#include "game/session_keeper.h"

#include <QPointingDevice>

#include <functional>

// Rule H6: the back gesture of Android, the swipe from the left edge on the iPhone and the visible buttons close only
// the topmost thing. All of them end in goBack() of the window.
class TestBack : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyLayerClosesOnItsOwn_data();
    void everyLayerClosesOnItsOwn();
    void topmostComesFirst();
    void previewClosesFirst();
    void nothingLeftLeavesTheApp();
    void presentingEndsWithItsPage();
    void visibleWaysBack_data();
    void visibleWaysBack();

    void swipeGoesBack();
    void swipeThatIsNone_data();
    void swipeThatIsNone();
    void swipeNeedsAnIphone();
    void swipeClicksNothing();
    void swipeAtTheBoardMovesThePiece();
    void swipeWorksOverQuestions();
    void touchThatClosesAMenuIsEnough();
    void listsStillScroll();
    void graphStillFollowsTheFinger();

private:
    enum class Way { Function, Gesture, Swipe };

    QString view() { return app_->window()->property("view").toString(); }
    QString layer() { return app_->window()->property("topLayer").toString(); }
    void setView(const char *name) { app_->window()->setProperty("view", name); }
    QObject *commands() { return app_->item("AnalysisPage") ? app_->item("AnalysisPage")->property("commands").value<QObject *>() : nullptr; }
    void back(Way way)
    {
        switch (way) {
        case Way::Function: QMetaObject::invokeMethod(app_->window(), "goBack"); break;
        // Android sends this key. Popups of Qt only close with it on Android, elsewhere with Escape.
        case Way::Gesture: QTest::keyClick(app_->window(), QStringList{"promotion", "filter"}.contains(layer()) ? Qt::Key_Escape : Qt::Key_Back); break;
        case Way::Swipe: swipe({4, app_->window()->height() - 150}, {200, app_->window()->height() - 145}); break;
        }
        app_->window()->grabWindow();
    }
    static QPointingDevice *finger()
    {
        static QPointingDevice *finger = QTest::createTouchDevice();
        return finger;
    }
    void swipe(const QPoint &from, const QPoint &to, bool releases = true)
    {
        QTest::touchEvent(app_->window(), finger()).press(0, from);
        for (int step = 1; step <= 10; ++step)
            QTest::touchEvent(app_->window(), finger()).move(0, from + (to - from) * step / 10);
        if (releases)
            QTest::touchEvent(app_->window(), finger()).release(0, to);
    }
    // Brings something on top of the board. Returns false if that is not possible here.
    void open(const QString &what);

    FakeChessCom site_; // knows no games
    std::unique_ptr<AppWindow> app_;
};

void TestBack::init()
{
    QSettings().clear();
    app_ = std::make_unique<AppWindow>(site_.settings());
    app_->window()->setProperty("phone", true);
    app_->window()->setProperty("swipesBack", true);
    QVERIFY(app_->open({393, 852}));
}

void TestBack::cleanup()
{
    QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
    app_.reset();
}

void TestBack::open(const QString &what)
{
    if (what == "unsavedQuestion") {
        app_->drag("e2", "e4");
        app_->load("1. d4 *");
        QTRY_VERIFY(app_->itemWithText("Verwerfen"));
    } else if (what == "keepQuestion") {
        setView("friend");
        auto *game = app_->singleton<FriendGame>("FriendGame");
        game->setName("Anna");
        game->createRoom(0, 0, FriendGame::White, true);
        QTRY_VERIFY(app_->itemWithText("Nicht sichern"));
    } else if (what == "filter") {
        app_->load("Player");
        QMetaObject::invokeMethod(app_->item("LoadPage"), "openFilter");
        QTRY_VERIFY(app_->itemWithText("Partien filtern"));
    } else if (what == "promotion") {
        app_->load("7k/P7/8/8/8/8/8/K7 w - - 0 1");
        app_->drag("a7", "a8");
        QTRY_VERIFY(app_->session()->promotionSquare() >= 0);
    } else if (what == "choices") {
        app_->load("1. e4 *\n\n1. d4 *");
    } else if (what == "username") {
        // Nobody says who has played, so the app asks for a name.
        site_.archive.special["/callback/live/game/123456789"] = {500};
        app_->loader()->loadText("https://www.chess.com/game/live/123456789");
        QTRY_VERIFY(app_->loader()->isUsernameNeeded());
    } else if (what == "results") {
        app_->load("Player");
    } else if (what == "presentPage") {
        app_->loadExample();
        QMetaObject::invokeMethod(commands(), "presentRequested");
        setView("friend");
    } else if (what == "overview") {
        app_->resize({360, 560}); // Everything beside the moves takes the place of the board.
        app_->loadExample();
        app_->window()->setProperty("wantsOverview", true);
    } else if (what == "drawing") {
        commands()->property("draw").value<QObject *>()->setProperty("checked", true);
    } else {
        setView(qPrintable(what));
    }
    app_->window()->grabWindow();
}

void TestBack::everyLayerClosesOnItsOwn_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("layer");
    QTest::addColumn<QString>("after"); // view
    QTest::newRow("question about unsaved moves") << "unsavedQuestion" << "unsavedQuestion" << "analysis";
    QTest::newRow("question about keeping games") << "keepQuestion" << "keepQuestion" << "friend";
    QTest::newRow("filter") << "filter" << "filter" << "load";
    QTest::newRow("choice of a piece") << "promotion" << "promotion" << "analysis";
    QTest::newRow("choice of a game") << "choices" << "choices" << "load";
    QTest::newRow("name of a player") << "username" << "username" << "load";
    QTest::newRow("results") << "results" << "results" << "load";
    QTest::newRow("page for presenting") << "presentPage" << "presentPage" << "analysis";
    QTest::newRow("overview") << "overview" << "overview" << "analysis";
    QTest::newRow("drawing") << "drawing" << "drawing" << "analysis";
    QTest::newRow("loading") << "load" << "view" << "analysis";
    QTest::newRow("friend") << "friend" << "view" << "analysis";
    QTest::newRow("appearance") << "appearance" << "view" << "analysis";
    QTest::newRow("settings of the analysis") << "analysisSettings" << "view" << "analysis";
    QTest::newRow("settings of games") << "friendSettings" << "view" << "friend";
}

void TestBack::everyLayerClosesOnItsOwn()
{
    QFETCH(QString, what);
    QFETCH(QString, layer);
    QFETCH(QString, after);
    for (const Way way : {Way::Function, Way::Gesture, Way::Swipe}) {
        cleanup();
        init();
        open(what);
        QCOMPARE(this->layer(), layer);
        back(way);
        QTRY_COMPARE(view(), after);
        QTRY_VERIFY(this->layer() != layer || after == "friend");
        QVERIFY(app_->window()->isVisible());
        QVERIFY(!app_->session()->isAsking() && app_->session()->promotionSquare() < 0);
        // What was closed is closed, and nothing below it.
        if (what == "unsavedQuestion")
            QCOMPARE(app_->session()->currentNode(), 1);
        if (what == "promotion")
            QCOMPARE(app_->board(), "7k/P7/8/8/8/8/8/K7");
        if (what == "filter")
            QCOMPARE(this->layer(), "results");
    }
}

void TestBack::topmostComesFirst()
{
    // From below to the top: drawing, results of the search, filter
    open("drawing");
    open("filter");
    const QStringList expected{"filter", "results", "view", "drawing", ""};
    for (const QString &layer : expected) {
        QCOMPARE(this->layer(), layer);
        back(Way::Swipe);
    }
    QCOMPARE(view(), "analysis");
}

void TestBack::previewClosesFirst()
{
    app_->load("1. e4 (1. d4 d5) e5 *");
    open("drawing");
    auto *preview = app_->singleton<MovePreview>("MovePreview");
    app_->window()->grabWindow();
    const std::function<QQuickItem *(QQuickItem *)> moveIn = [&moveIn](QQuickItem *item) -> QQuickItem * {
        if (item->isVisible() && item->property("path").value<MovePath>().node >= 0)
            return item;
        for (QQuickItem *child : item->childItems()) {
            if (QQuickItem *found = moveIn(child))
                return found;
        }
        return nullptr;
    };
    QQuickItem *move = moveIn(app_->item("MoveList"));
    QVERIFY(move);
    preview->show(move);
    QVERIFY(preview->source());
    QCOMPARE(layer(), "preview");
    back(Way::Gesture);
    QVERIFY(!preview->source());
    QCOMPARE(layer(), "drawing");
}

void TestBack::nothingLeftLeavesTheApp()
{
    QCOMPARE(layer(), "");
    back(Way::Swipe); // An app on the iPhone cannot close itself.
    QVERIFY(app_->window()->isVisible());
    // Nobody takes the key, so Android gets it.
    const QList<QObject *> children = app_->window()->findChildren<QObject *>();
    for (const QObject *child : children) {
        if (child->inherits("QQuickShortcut") && child->property("sequence").toString() == "Back")
            QVERIFY(!child->property("enabled").toBool());
    }
    back(Way::Gesture);
    QCOMPARE(view(), "analysis");
    QVERIFY(app_->window()->isVisible());
}

// Otherwise "Mit Freund" would show this page again instead of the lobby.
void TestBack::presentingEndsWithItsPage()
{
    open("presentPage");
    QVERIFY(app_->itemWithText("Zurück zur Analyse"));
    back(Way::Gesture);
    QCOMPARE(view(), "analysis");
    setView("friend");
    app_->window()->grabWindow();
    QVERIFY(!app_->itemWithText("Zurück zur Analyse"));
    QVERIFY(app_->itemWithText("Raum erstellen"));
}

// The iPhone has no gesture that everybody knows, so everything has a button as well.
void TestBack::visibleWaysBack_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("button");
    QTest::newRow("question about unsaved moves") << "unsavedQuestion" << "Abbrechen";
    QTest::newRow("question about keeping games") << "keepQuestion" << "Abbrechen";
    QTest::newRow("filter") << "filter" << "Zurück ohne Änderung";
    QTest::newRow("choice of a piece") << "promotion" << "Zug nicht ausführen";
    QTest::newRow("choice of a game") << "choices" << "Auswahl schließen";
    QTest::newRow("name of a player") << "username" << "Zurück zur Eingabe";
    QTest::newRow("results") << "results" << "Zurück zur Eingabe";
    QTest::newRow("page for presenting") << "presentPage" << "Zurück zur Analyse";
    QTest::newRow("overview") << "overview" << "Zurück zum Brett";
    QTest::newRow("loading") << "load" << "Zurück zum Brett";
    QTest::newRow("friend") << "friend" << "Zurück zum Brett";
    QTest::newRow("appearance") << "appearance" << "Zurück zum Brett";
    QTest::newRow("settings of the analysis") << "analysisSettings" << "Zurück zur Analyse";
    QTest::newRow("settings of games") << "friendSettings" << "Zurück zu „Mit Freund“";
}

void TestBack::visibleWaysBack()
{
    QFETCH(QString, what);
    QFETCH(QString, button);
    for (const QSize &size : {QSize(393, 852), QSize(852, 393)}) {
        cleanup();
        init();
        app_->resize(size);
        open(what);
        const QString before = layer();
        QQuickItem *item = app_->itemWithText(button);
        QVERIFY2(item, qPrintable(button));
        const QRectF area = AppWindow::area(item);
        QVERIFY(area.width() >= 44 && area.height() >= 44);
        QVERIFY(QRectF(QPointF(), app_->window()->size()).contains(area));
        app_->click(item);
        QTRY_VERIFY(layer() != before || view() == "friend");
        QVERIFY(!app_->itemWithText(button) || what == "username" || what == "friendSettings");
    }
}

void TestBack::swipeGoesBack()
{
    setView("appearance");
    swipe({4, 700}, {150, 700}, false);
    QCOMPARE(view(), "appearance"); // The finger can still go back.
    QTest::touchEvent(app_->window(), finger()).release(0, {150, 700});
    QCOMPARE(view(), "analysis");
    // Slow and slanted, but clearly to the side
    setView("appearance");
    swipe({15, 600}, {120, 640});
    QCOMPARE(view(), "analysis");
}

void TestBack::swipeThatIsNone_data()
{
    QTest::addColumn<QList<QPoint>>("way");
    QTest::newRow("tap") << QList<QPoint>{{4, 700}, {4, 700}};
    QTest::newRow("too short") << QList<QPoint>{{4, 700}, {50, 700}};
    QTest::newRow("changed the mind") << QList<QPoint>{{4, 700}, {200, 700}, {20, 700}};
    QTest::newRow("downwards") << QList<QPoint>{{4, 500}, {6, 700}};
    QTest::newRow("first down, then to the side") << QList<QPoint>{{4, 500}, {5, 560}, {250, 560}};
    QTest::newRow("steep") << QList<QPoint>{{4, 500}, {104, 650}};
    QTest::newRow("not from the edge") << QList<QPoint>{{40, 700}, {300, 700}};
    QTest::newRow("to the left") << QList<QPoint>{{300, 700}, {10, 700}};
}

void TestBack::swipeThatIsNone()
{
    QFETCH(QList<QPoint>, way);
    setView("friendSettings");
    QPointingDevice *finger = this->finger();
    QTest::touchEvent(app_->window(), finger).press(0, way[0]);
    for (qsizetype i = 1; i < way.size(); ++i) {
        for (int step = 1; step <= 10; ++step)
            QTest::touchEvent(app_->window(), finger).move(0, way[i - 1] + (way[i] - way[i - 1]) * step / 10);
    }
    QTest::touchEvent(app_->window(), finger).release(0, way.constLast());
    QCOMPARE(view(), "friendSettings");

    // A second finger
    QTest::touchEvent(app_->window(), finger).press(0, {4, 700});
    QTest::touchEvent(app_->window(), finger).stationary(0).press(1, {200, 700});
    QTest::touchEvent(app_->window(), finger).move(0, {200, 700}).stationary(1);
    QTest::touchEvent(app_->window(), finger).release(0, {200, 700}).release(1, {200, 700});
    QCOMPARE(view(), "friendSettings");
}

// Android has its own gesture, and nobody expects this one there.
void TestBack::swipeNeedsAnIphone()
{
    app_->window()->setProperty("swipesBack", false);
    setView("appearance");
    back(Way::Swipe);
    QCOMPARE(view(), "appearance");
}

void TestBack::swipeClicksNothing()
{
    // The buttons of this page are nearly as wide as the window, so the finger is lifted on the same one.
    setView("load");
    app_->window()->grabWindow();
    QQuickItem *button = app_->itemWithText("Beispielpartie laden");
    QVERIFY(button);
    const int y = AppWindow::center(button).y();
    swipe({18, y}, {250, y});
    app_->waitForLoader();
    QCOMPARE(view(), "analysis");
    QCOMPARE(app_->session()->game().mainLine().size(), 1);
    // Afterwards everything can be used again.
    setView("load");
    app_->window()->grabWindow();
    app_->click(app_->itemWithText("Beispielpartie laden"));
    app_->waitForLoader();
    QCOMPARE(app_->session()->game().mainLine().size(), 34);
}

void TestBack::swipeAtTheBoardMovesThePiece()
{
    app_->load("4k3/8/8/8/8/8/8/R3K3 w - - 0 1");
    open("drawing");
    commands()->property("draw").value<QObject *>()->setProperty("checked", false);
    setView("analysis");
    const QRectF board = AppWindow::area(app_->item("Board"));
    QVERIFY(board.left() < 20); // So the edge of the board belongs to the edge of the screen.
    const int y = app_->square("a1").y();
    swipe({int(board.left()) + 3, y}, {app_->square("d1").x(), y});
    QCOMPARE(app_->board(), "4k3/8/8/8/8/8/8/3RK3");
    // Even where there is no piece, and something could be closed
    app_->window()->setProperty("returnsToResults", true);
    const int empty = app_->square("a4").y();
    swipe({int(board.left()) + 3, empty}, {300, empty});
    QCOMPARE(view(), "analysis");
    QCOMPARE(layer(), "openedResult");
    // Beside the board it works.
    back(Way::Swipe);
    QCOMPARE(view(), "load");
}

// The board is below the question, so nothing there can be dragged.
void TestBack::swipeWorksOverQuestions()
{
    open("unsavedQuestion");
    const int y = app_->square("a4").y();
    swipe({10, y}, {250, y});
    QTRY_VERIFY(!app_->session()->isAsking());
    QCOMPARE(app_->session()->currentNode(), 1);
}

// Touching the window beside the choice of a piece closes it. The view below must not close, too.
void TestBack::touchThatClosesAMenuIsEnough()
{
    open("promotion");
    app_->window()->setProperty("returnsToResults", true);
    back(Way::Swipe);
    QTRY_VERIFY(app_->session()->promotionSquare() < 0);
    QCOMPARE(view(), "analysis");
    QCOMPARE(layer(), "openedResult");
}

void TestBack::listsStillScroll()
{
    setView("appearance");
    app_->window()->grabWindow();
    QQuickItem *list = app_->item("ScrollColumn");
    QVERIFY(list);
    QCOMPARE(list->property("contentY").toDouble(), 0);
    swipe({14, 780}, {18, 500});
    QTRY_VERIFY(list->property("contentY").toDouble() > 100);
    QCOMPARE(view(), "appearance");
}

void TestBack::graphStillFollowsTheFinger()
{
    app_->loadExample();
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    analysis->setShared(true, true);
    // Enough for the graph to appear
    for (const auto id : app_->session()->game().mainLine())
        analysis->takeShared(id, {.depth = 10, .variations = {{Centipawns{20}, {"e2e4"}}}}, true);
    app_->resize({393, 1400}); // Below the board, there is space for the graph with every font.
    app_->window()->setProperty("returnsToResults", true);
    QQuickItem *graph = nullptr;
    QTRY_VERIFY((graph = app_->item("EvaluationGraph")));
    const QRectF area = AppWindow::area(graph);
    QVERIFY(area.left() < 20);
    swipe({int(area.left()) + 2, int(area.center().y())}, {int(area.center().x()), int(area.center().y())});
    QCOMPARE(view(), "analysis");
    QVERIFY(app_->session()->currentNode() > 10);
}

int main(int argc, char **argv)
{
    return runAppTest<TestBack>(argc, argv);
}
#include "tst_back.moc"
