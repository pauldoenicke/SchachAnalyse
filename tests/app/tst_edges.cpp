// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_chesscom.h"

#include "analysis/game_analysis.h"
#include "analysis/move_preview.h"
#include "friend/friend_game.h"
#include "game/move_path.h"

#include <QMarginsF>
#include <QPointingDevice>
#include <QQmlProperty>

#include <algorithm>
#include <functional>
#include <map>

// Rule H5: on a phone, the colors reach to the edges of the display. Whatever can be read or touched stays out of the
// areas of camera, status bar, home indicator and buttons of the system.
class TestEdges : public QObject
{
    Q_OBJECT

private slots:
    void cleanup();

    void windowUsesTheWholeDisplay();
    void everythingStaysInside_data();
    void everythingStaysInside();
    void colorsReachTheEdges_data();
    void colorsReachTheEdges();
    void spaceIsNotLostTwice();
    void nothingJumpsAtTheStart();
    void phoneWithoutMarginsStarts();
    void swipeStartsAtTheDisplay();

private:
    void start(const QSize &size, const QMarginsF &margins, int textSize = 100);
    void setMargins(const QMarginsF &margins);
    void open(const QString &what);
    QStringList outside();
    QStringList otherColors();

    // Of the ApplicationWindow, inside its padding
    QQuickItem *content() { return app_->window()->property("contentItem").value<QQuickItem *>(); }
    QRectF space() const { return QRectF(QPointF(0, 0), QSizeF(app_->window()->size())).marginsRemoved(covered_); }

    FakeChessCom site_; // knows no games
    std::unique_ptr<AppWindow> app_;
    QMarginsF covered_; // by the system or the keyboard
};

namespace {

const QStringList kScenes{"analysis", "load", "friend", "appearance", "analysisSettings", "friendSettings",
    "moves", "message", "preview", "promotion", "choices", "username", "results", "filter",
    "unsavedQuestion", "friendQuestion", "keepQuestion", "overwriteQuestion", "lostQuestion", "loadKeyboard", "filterKeyboard"};

void addPhones()
{
    QTest::addColumn<QSize>("size");
    QTest::addColumn<QMarginsF>("margins");
    // Left, top, right, bottom
    QTest::newRow("iPhone 16 Pro Max") << QSize(440, 956) << QMarginsF(0, 62, 0, 34);
    QTest::newRow("iPhone 16 Pro Max, lying") << QSize(956, 440) << QMarginsF(62, 0, 62, 21);
    QTest::newRow("iPhone 15") << QSize(393, 852) << QMarginsF(0, 59, 0, 34);
    QTest::newRow("small phone") << QSize(360, 800) << QMarginsF();
    QTest::newRow("Android, gestures") << QSize(412, 915) << QMarginsF(0, 52, 0, 24);
    QTest::newRow("Android, three buttons") << QSize(412, 915) << QMarginsF(0, 52, 0, 48);
    QTest::newRow("Android, lying, camera left") << QSize(915, 412) << QMarginsF(52, 24, 48, 0);
    QTest::newRow("Android, lying, camera right") << QSize(915, 412) << QMarginsF(48, 24, 52, 0);
}

QString describe(const QRectF &area)
{
    return QStringLiteral("%1,%2 %3x%4").arg(area.x()).arg(area.y()).arg(area.width()).arg(area.height());
}

// Something with a text, a picture, or that reacts to a finger
bool isContent(QQuickItem *item)
{
    if (item->inherits("QQuickOverlay") || item->inherits("QQuickRootItem"))
        return false;
    if (item->inherits("QQuickText") || item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit"))
        return !item->property("text").toString().isEmpty();
    return item->inherits("QQuickAbstractButton") || item->inherits("QQuickMouseArea") || item->inherits("QQuickSlider")
        || item->inherits("QQuickImage") || QByteArray(item->metaObject()->className()).startsWith("Board_QML");
}

// The color of most of the pixels
QRgb mainColor(const QImage &line)
{
    std::map<QRgb, int> counts;
    for (int y = 0; y < line.height(); ++y) {
        for (int x = 0; x < line.width(); ++x)
            ++counts[line.pixel(x, y)];
    }
    return std::ranges::max_element(counts, {}, [](const auto &entry) { return entry.second; })->first;
}

bool isSimilar(QRgb a, QRgb b)
{
    // The background is a gradient.
    constexpr int kMost = 6;
    return std::abs(qRed(a) - qRed(b)) <= kMost && std::abs(qGreen(a) - qGreen(b)) <= kMost && std::abs(qBlue(a) - qBlue(b)) <= kMost;
}

} // namespace

void TestEdges::cleanup()
{
    if (app_)
        QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
    app_.reset();
}

void TestEdges::setMargins(const QMarginsF &margins)
{
    QQmlProperty property(app_->window(), "SafeArea.additionalMargins", qmlContext(app_->window()));
    QVERIFY(property.write(QVariant::fromValue(margins)));
    covered_ = margins;
}

void TestEdges::start(const QSize &size, const QMarginsF &margins, int textSize)
{
    app_.reset();
    QSettings().clear();
    app_ = std::make_unique<AppWindow>(site_.settings());
    app_->window()->setProperty("phone", true);
    app_->window()->setProperty("swipesBack", true);
    app_->appearance()->setTextSize(textSize);
    setMargins(margins);
    QVERIFY(app_->open(size));
    QTRY_COMPARE(content()->opacity(), 1);
}

void TestEdges::open(const QString &what)
{
    QQuickWindow *window = app_->window();
    if (what == "moves") {
        app_->loadExample();
    } else if (what == "message") {
        app_->load("1. e4 *");
        for (QObject *message : window->contentItem()->findChildren<QObject *>()) {
            if (QByteArray(message->metaObject()->className()).startsWith("MessageBox_QML"))
                message->setProperty("text", QStringLiteral("Die Datei konnte nicht gelesen werden. Bitte eine andere wählen."));
        }
    } else if (what == "preview") {
        app_->load("1. e4 (1. d4 d5) e5 *");
        window->grabWindow();
        const std::function<QQuickItem *(QQuickItem *)> moveIn = [&moveIn](QQuickItem *item) -> QQuickItem * {
            if (item->isVisible() && item->property("path").value<MovePath>().node >= 0)
                return item;
            for (QQuickItem *child : item->childItems()) {
                if (QQuickItem *found = moveIn(child))
                    return found;
            }
            return nullptr;
        };
        QQuickItem *move = moveIn(app_->item("AnalysisPage"));
        QVERIFY(move);
        QTest::mouseMove(window, AppWindow::center(move));
        move->forceActiveFocus(Qt::TabFocusReason);
        QTRY_VERIFY(app_->item("PreviewBoard"));
    } else if (what == "promotion") {
        app_->load("7k/P7/8/8/8/8/8/K7 w - - 0 1");
        app_->drag("a7", "a8");
        QTRY_VERIFY(app_->session()->promotionSquare() >= 0);
    } else if (what == "choices") {
        app_->load("1. e4 *\n\n1. d4 *");
    } else if (what == "username") {
        site_.archive.special["/callback/live/game/123456789"] = {500};
        app_->loader()->loadText("https://www.chess.com/game/live/123456789");
        QTRY_VERIFY(app_->loader()->isUsernameNeeded());
    } else if (what == "results") {
        app_->load("Player");
    } else if (what.startsWith("filter")) {
        app_->load("Player");
        QMetaObject::invokeMethod(app_->item("LoadPage"), "openFilter");
        QTRY_VERIFY(app_->itemWithText("Partien filtern"));
    } else if (what == "unsavedQuestion") {
        app_->drag("e2", "e4");
        app_->load("1. d4 *");
        QTRY_VERIFY(app_->itemWithText("Verwerfen"));
    } else if (what == "keepQuestion") {
        window->setProperty("view", "friend");
        auto *game = app_->singleton<FriendGame>("FriendGame");
        game->setName("Anna");
        game->createRoom(0, 0, FriendGame::White, true);
        QTRY_VERIFY(app_->itemWithText("Nicht sichern"));
    } else if (what == "friendQuestion" || what == "overwriteQuestion" || what == "lostQuestion") {
        const QByteArray type = what == "friendQuestion" ? "FriendQuestion_QML" : what == "lostQuestion" ? "DeleteLostQuestion_QML" : "OverwriteQuestion_QML";
        QObject *question = nullptr;
        for (QObject *object : window->findChildren<QObject *>()) {
            if (QByteArray(object->metaObject()->className()).startsWith(type))
                question = object;
        }
        QVERIFY(question);
        QVERIFY(QMetaObject::invokeMethod(question, "open"));
    } else {
        window->setProperty("view", what == "loadKeyboard" ? QStringLiteral("load") : what);
    }
    if (what.endsWith("Keyboard")) {
        const double height = window->height() > window->width() ? 336 : 200;
        window->setProperty("keyboardHeight", height);
        covered_.setBottom(height);
    }
    window->grabWindow();
    QTest::qWait(1);
    window->grabWindow();
}

// Everything that reaches out of the safe area
QStringList TestEdges::outside()
{
    QStringList found;
    const QRectF allowed = space().adjusted(-0.5, -0.5, 0.5, 0.5);
    const std::function<void(QQuickItem *, QRectF)> look = [&](QQuickItem *item, QRectF visible) {
        if (!item->isVisible() || item->opacity() == 0)
            return;
        const QRectF area = AppWindow::area(item);
        // What scrolls is cut off by its page.
        if (item->clip())
            visible &= area;
        if (const QRectF shown = area & visible; isContent(item) && !shown.isEmpty() && !allowed.contains(shown)) {
            found << QStringLiteral("%1 „%2“ at %3").arg(QString::fromLatin1(item->metaObject()->className()).section("_QML", 0, 0),
                                                       item->property("text").toString().left(30), describe(shown));
        }
        for (QQuickItem *child : item->childItems())
            look(child, visible);
    };
    look(app_->window()->contentItem(), QRectF(QPointF(0, 0), QSizeF(app_->window()->size())));
    return found;
}

// Compares each edge of the window with the line where the contents may begin.
QStringList TestEdges::otherColors()
{
    const QImage picture = app_->window()->grabWindow();
    const QRect inner = space().toRect();
    const QRect outer = picture.rect();
    struct Edge { const char *name; int margin; QRect edge; QRect next; };
    // Without the corners, two of the colors meet there.
    const Edge edges[]{
        {"top", inner.top(), {inner.left(), 0, inner.width(), 1}, {inner.left(), inner.top(), inner.width(), 1}},
        {"bottom", outer.bottom() - inner.bottom(), {inner.left(), outer.bottom(), inner.width(), 1}, {inner.left(), inner.bottom(), inner.width(), 1}},
        {"left", inner.left(), {0, inner.top(), 1, inner.height()}, {inner.left(), inner.top(), 1, inner.height()}},
        {"right", outer.right() - inner.right(), {outer.right(), inner.top(), 1, inner.height()}, {inner.right(), inner.top(), 1, inner.height()}},
    };
    QStringList found;
    for (const Edge &edge : edges) {
        if (edge.margin <= 0)
            continue;
        const QRgb atEdge = mainColor(picture.copy(edge.edge));
        const QRgb inside = mainColor(picture.copy(edge.next));
        if (!isSimilar(atEdge, inside))
            found << QStringLiteral("%1: %2 beside %3").arg(edge.name, QColor(atEdge).name(), QColor(inside).name());
    }
    return found;
}

void TestEdges::windowUsesTheWholeDisplay()
{
    app_ = AppWindow::phone();
    // Otherwise Qt makes the window smaller, with empty bars around it.
    QVERIFY(app_->window()->flags() & Qt::ExpandedClientAreaHint);
    app_ = std::make_unique<AppWindow>();
    QVERIFY(!(app_->window()->flags() & Qt::ExpandedClientAreaHint));
}

void TestEdges::everythingStaysInside_data()
{
    addPhones();
}

void TestEdges::everythingStaysInside()
{
    QFETCH(QSize, size);
    QFETCH(QMarginsF, margins);
    QStringList problems;
    for (const int textSize : {100, 200}) {
        for (const QString &scene : kScenes) {
            start(size, margins, textSize);
            open(scene);
            if (QTest::currentTestFailed())
                return;
            const QStringList found = outside();
            for (const QString &problem : found)
                problems << QStringLiteral("%1 at %2 %: %3").arg(scene).arg(textSize).arg(problem);
            if (!app_->errors().isEmpty())
                problems << app_->errors();
        }
    }
    QVERIFY2(problems.isEmpty(), qPrintable("\n" + problems.join('\n')));
}

void TestEdges::colorsReachTheEdges_data()
{
    addPhones();
}

void TestEdges::colorsReachTheEdges()
{
    QFETCH(QSize, size);
    QFETCH(QMarginsF, margins);
    QStringList problems;
    // One of each kind: beside the board and in place of it, with a sheet and with a question
    for (const QString scene : {"moves", "load", "filter", "unsavedQuestion"}) {
        start(size, margins);
        open(scene);
        if (QTest::currentTestFailed())
            return;
        for (const char *theme : {"classic", "ocean"}) {
            app_->appearance()->applyTheme(theme);
            for (const Appearance::ColorMode mode : {Appearance::Light, Appearance::Dark}) {
                app_->appearance()->setColorMode(mode);
                const QStringList found = otherColors();
                for (const QString &problem : found)
                    problems << QStringLiteral("%1, %2 %3, %4").arg(scene, theme, mode == Appearance::Dark ? "dark" : "light", problem);
            }
        }
    }
    QVERIFY2(problems.isEmpty(), qPrintable("\n" + problems.join('\n')));
}

void TestEdges::spaceIsNotLostTwice()
{
    start({440, 956}, {0, 62, 0, 34});
    QCOMPARE(AppWindow::area(app_->item("BoardView")).top(), 62);
    QCOMPARE(AppWindow::area(app_->item("NavigationBar")).bottom(), 956 - 34);
    QCOMPARE(AppWindow::area(app_->item("BoardView")).width(), 440 - 2 * 8);
    start({956, 440}, {62, 0, 62, 21});
    QCOMPARE(AppWindow::area(app_->item("NavigationBar")).left(), 62);
}

void TestEdges::nothingJumpsAtTheStart()
{
    app_ = AppWindow::phone();
    app_->resize({440, 956});
    // The window is there, but the system has not told about its margins yet.
    QCOMPARE(content()->opacity(), 0);
    setMargins({0, 62, 0, 34});
    QCOMPARE(content()->opacity(), 1);
    QCOMPARE(AppWindow::area(app_->item("BoardView")).top(), 62);
}

void TestEdges::phoneWithoutMarginsStarts()
{
    app_ = AppWindow::phone();
    QVERIFY(app_->open({360, 800}));
    QTRY_COMPARE_WITH_TIMEOUT(content()->opacity(), 1, 1000);
}

void TestEdges::swipeStartsAtTheDisplay()
{
    start({956, 440}, {62, 0, 62, 21});
    app_->window()->setProperty("view", "load");
    QPointingDevice *finger = QTest::createTouchDevice();
    const auto swipe = [&](int from) {
        QTest::touchEvent(app_->window(), finger).press(0, {from, 300});
        for (int x = from; x <= from + 200; x += 20)
            QTest::touchEvent(app_->window(), finger).move(0, {x, 302});
        QTest::touchEvent(app_->window(), finger).release(0, {from + 200, 302});
    };
    swipe(66); // where the contents begin
    QCOMPARE(app_->window()->property("view").toString(), "load");
    swipe(4);
    QCOMPARE(app_->window()->property("view").toString(), "analysis");
}

int main(int argc, char **argv)
{
    return runAppTest<TestEdges>(argc, argv);
}
#include "tst_edges.moc"
