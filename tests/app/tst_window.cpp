// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include <algorithm>

class TestWindow : public QObject
{
    Q_OBJECT

private slots:
    void version();
    void everyViewLoadsWithoutQmlErrors();
    void commandsWorkByKeyboard();
    void dialogsOpen();
    void escapeClosesOneThingAtATime();
    void placementSurvivesRestart();
};

void TestWindow::version()
{
    QCOMPARE(QCoreApplication::applicationVersion(), QStringLiteral(EXPECTED_VERSION));
}

void TestWindow::everyViewLoadsWithoutQmlErrors()
{
    AppWindow app;
    QVERIFY2(app.window(), qPrintable(app.errors().join('\n')));
    QCOMPARE(app.window()->title(), QStringLiteral("SchachAnalyse"));
    QCOMPARE(app.window()->minimumSize(), QSize(480, 640));
    QVERIFY(app.open());

    app.loader()->loadExample();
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
    app.loader()->loadExample();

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

int main(int argc, char **argv)
{
    return runAppTest<TestWindow>(argc, argv);
}
#include "tst_window.moc"
