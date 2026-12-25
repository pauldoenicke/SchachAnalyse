// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "settings/window_placement.h"

#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QScreen>

#include <algorithm>
#include <string>
#include <vector>

static constexpr int kTitleBar = 40;

class TestWindow : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { QSettings().clear(); } // even after a failure
    void version();
    void everyViewLoadsWithoutQmlErrors();
    void commandsWorkByKeyboard();
    void dialogsOpen();
    void escapeClosesOneThingAtATime();
    void placementSurvivesRestart();
    void stateSurvivesRestart_data();
    void stateSurvivesRestart();
    void normalSizeSurvivesTheMaximizedState();
    void fullScreenKeepsTheMaximizedState();
    void windowStaysOnTheScreens_data();
    void windowStaysOnTheScreens();
    void lostScreenIsNoticed();
};

void TestWindow::version()
{
    QCOMPARE(QCoreApplication::applicationVersion(), QStringLiteral(EXPECTED_VERSION));
}

void TestWindow::everyViewLoadsWithoutQmlErrors()
{
    AppWindow app;
    QVERIFY2(app.window(), qPrintable(app.errors().join('\n')));
    QCOMPARE(app.window()->title(), QStringLiteral("OwlMate"));
    QCOMPARE(app.window()->minimumSize(), QSize(480, 640));
    QVERIFY(app.open());

    app.loadExample();
    for (const char *view : {"load", "appearance", "analysis"}) {
        app.window()->setProperty("view", view);
        QVERIFY(!app.window()->grabWindow().isNull());
    }
    QVERIFY2(app.errors().isEmpty(), qPrintable(app.errors().join('\n')));
}

void TestWindow::commandsWorkByKeyboard()
{
    AppWindow app;
    QVERIFY(app.open());
    app.loadExample();

    QTest::keyClick(app.window(), Qt::Key_Right);
    QTest::keyClick(app.window(), Qt::Key_Right);
    QCOMPARE(app.session()->currentNode(), 2);
    QTest::keyClick(app.window(), Qt::Key_Left);
    QCOMPARE(app.session()->currentNode(), 1);
    QTest::keyClick(app.window(), Qt::Key_End);
    QCOMPARE(app.session()->currentNode(), 33);
    QTest::keyClick(app.window(), Qt::Key_Home);
    QCOMPARE(app.session()->currentNode(), 0);

    QTest::keyClick(app.window(), Qt::Key_F);
    QCOMPARE(app.item("Board")->property("flipped").toBool(), true);
    QTest::keyClick(app.window(), Qt::Key_N, Qt::ControlModifier);
    QVERIFY(app.session()->atEnd());

    // While typing, the keys belong to the text field.
    QTest::keyClick(app.window(), Qt::Key_L, Qt::ControlModifier);
    QCOMPARE(app.window()->property("view").toString(), "load");
    QTest::keyClick(app.window(), Qt::Key_F);
    QCOMPARE(app.item("Board")->property("flipped").toBool(), true);
}

void TestWindow::dialogsOpen()
{
    for (const auto key : {Qt::Key_O, Qt::Key_S}) {
        AppWindow app;
        QVERIFY(app.open());
        // Without native dialogs Qt draws them itself, in a window of their own.
        QTest::keyClick(app.window(), key, Qt::ControlModifier);
        QTRY_VERIFY(std::ranges::any_of(QGuiApplication::topLevelWindows(), [&app](const QWindow *window) {
            return window != app.window() && window->isVisible();
        }));
        QVERIFY2(app.errors().isEmpty(), qPrintable(app.errors().join('\n')));
    }
}

void TestWindow::escapeClosesOneThingAtATime()
{
    AppWindow app;
    QVERIFY(app.open());
    QTest::keyClick(app.window(), Qt::Key_Z);
    app.window()->setProperty("view", "appearance");

    QTest::keyClick(app.window(), Qt::Key_Escape);
    QCOMPARE(app.window()->property("view").toString(), "analysis");
    QVERIFY(app.item("DrawingTools"));
    // Key of the back gesture on Android
    QTest::keyClick(app.window(), Qt::Key_Back);
    QVERIFY(!app.item("DrawingTools"));
}

void TestWindow::placementSurvivesRestart()
{
    {
        AppWindow app;
        QVERIFY(app.open());
        app.window()->setGeometry(20, 30, 700, 720);
        app.window()->close();
    }
    AppWindow app;
    QCOMPARE(app.window()->geometry(), QRect(20, 30, 700, 720));
}

void TestWindow::stateSurvivesRestart_data()
{
    QTest::addColumn<Qt::WindowStates>("states");
    QTest::newRow("maximized") << Qt::WindowStates(Qt::WindowMaximized);
    QTest::newRow("full screen") << Qt::WindowStates(Qt::WindowFullScreen);
    QTest::newRow("both") << (Qt::WindowMaximized | Qt::WindowFullScreen);
}

void TestWindow::stateSurvivesRestart()
{
    QFETCH(Qt::WindowStates, states);
    {
        AppWindow app;
        QVERIFY(app.open());
        app.window()->setWindowStates(states);
        app.window()->close();
    }
    AppWindow app;
    QCOMPARE(app.window()->windowStates(), states);
    app.window()->setWindowStates(Qt::WindowNoState);
    app.window()->close();
}

// Longer than WindowPlacement waits. A slow computer may take longer than that for a single frame, but timers of one
// event loop always fire in their order, unlike those that QTest::qWait() has just missed.
static void waitUntilSettled()
{
    QCoreApplication::processEvents();
    QEventLoop loop;
    QTimer::singleShot(400, &loop, &QEventLoop::quit);
    loop.exec();
}

void TestWindow::normalSizeSurvivesTheMaximizedState()
{
    {
        AppWindow app;
        QVERIFY(app.open());
        app.window()->setGeometry(40, 50, 600, 700);
        waitUntilSettled();
        app.window()->setWindowStates(Qt::WindowMaximized);
        waitUntilSettled();
        app.window()->close();
    }
    QCOMPARE(QSettings().value("window/geometry").toRect(), QRect(40, 50, 600, 700));
}

void TestWindow::fullScreenKeepsTheMaximizedState()
{
    AppWindow app;
    QVERIFY(app.open());
    app.window()->setWindowStates(Qt::WindowMaximized);
    QTest::keyClick(app.window(), Qt::Key_F11);
    QVERIFY(app.window()->windowStates().testFlag(Qt::WindowFullScreen));
    QTest::keyClick(app.window(), Qt::Key_F11);
    QCOMPARE(app.window()->windowStates(), Qt::WindowMaximized);
}

void TestWindow::windowStaysOnTheScreens_data()
{
    const QList<QRect> one{{0, 0, 1920, 1040}};
    const QList<QRect> two{{0, 0, 1920, 1040}, {1920, 0, 2560, 1440}};
    QTest::addColumn<QList<QRect>>("screens");
    QTest::addColumn<QRect>("stored");
    QTest::addColumn<QRect>("expected"); // invalid: anywhere
    QTest::newRow("fits") << one << QRect(100, 100, 1360, 860) << QRect(100, 100, 1360, 860);
    QTest::newRow("on the second screen") << two << QRect(2500, 300, 1360, 860) << QRect(2500, 300, 1360, 860);
    QTest::newRow("on both screens") << two << QRect(1500, 100, 1000, 800) << QRect(1500, 100, 1000, 800);
    QTest::newRow("second screen is gone") << one << QRect(2500, 300, 1360, 860) << QRect(280, 90, 1360, 860);
    QTest::newRow("screen on the left is gone") << one << QRect(-1500, 300, 1000, 800) << QRect();
    QTest::newRow("beyond the right edge") << one << QRect(1500, 100, 1000, 800) << QRect(920, 100, 1000, 800);
    QTest::newRow("title bar above the screen") << one << QRect(100, -300, 1000, 800) << QRect(100, 40, 1000, 800);
    QTest::newRow("title bar just above the screen") << one << QRect(100, 5, 1000, 800) << QRect(100, 40, 1000, 800);
    QTest::newRow("title bar on the screen above") << QList<QRect>{{0, 0, 1920, 1040}, {0, -1080, 1920, 1080}} << QRect(100, 5, 1000, 800) << QRect(100, 5, 1000, 800);
    QTest::newRow("larger than the screen") << QList<QRect>{{0, 0, 1280, 720}} << QRect(200, 100, 2400, 1300) << QRect(0, 40, 1280, 680);
    QTest::newRow("tiny") << one << QRect(100, 100, 10, 10) << QRect(100, 100, 480, 640);
}

void TestWindow::windowStaysOnTheScreens()
{
    QFETCH(QList<QRect>, screens);
    QFETCH(QRect, stored);
    QFETCH(QRect, expected);
    const QRect area = WindowPlacement::visibleArea(stored, kTitleBar, {480, 640}, screens);
    if (expected.isValid())
        QCOMPARE(area, expected);
    QRegion hidden(area.adjusted(0, -kTitleBar, 0, 0));
    for (const QRect &screen : screens)
        hidden -= screen;
    QVERIFY(hidden.isEmpty());
}

void TestWindow::lostScreenIsNoticed()
{
    QSettings().setValue("window/geometry", QRect(5000, 3000, 700, 720));
    AppWindow app;
    QVERIFY(QGuiApplication::primaryScreen()->availableGeometry().contains(app.window()->geometry()));
    QCOMPARE(app.window()->size(), QSize(700, 720));
}

int main(int argc, char **argv)
{
    // The usual one of 800 x 800 is too small for a window when it is scaled.
    const QTemporaryDir folder;
    QFile screen(folder.filePath("screen.json"));
    if (screen.open(QIODevice::WriteOnly))
        screen.write(R"({"windowFrameMargins": true, "screens": [{"name": "large", "x": 0, "y": 0, "width": 3840, "height": 2160, "logicalDpi": 96, "logicalBaseDpi": 96, "dpr": 1}]})");
    screen.close();
    std::string platform = "-platform";
    // Without the folder, because Qt splits this at every colon, also at the one of a drive such as C:.
    std::string configuration = "offscreen:configfile=screen.json";
    const auto restore = qScopeGuard([before = QDir::currentPath()] { QDir::setCurrent(before); });
    QDir::setCurrent(folder.path());
    std::vector<char *> arguments(argv, argv + argc);
    arguments.insert(arguments.begin() + 1, {platform.data(), configuration.data()});
    argc = static_cast<int>(arguments.size());
    arguments.push_back(nullptr);
    argv = arguments.data();
    return runAppTest<TestWindow>(argc, argv);
}
#include "tst_window.moc"
