// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTest>

class TestWindow : public QObject
{
    Q_OBJECT

private slots:
    void version();
    void loadsWithoutQmlErrors();
};

void TestWindow::version()
{
    setApplicationInfo();
    QCOMPARE(QCoreApplication::applicationVersion(), QStringLiteral(EXPECTED_VERSION));
}

void TestWindow::loadsWithoutQmlErrors()
{
    QQmlApplicationEngine engine;
    QStringList errors;
    connect(&engine, &QQmlEngine::warnings, this, [&errors](const QList<QQmlError> &warnings) {
        for (const QQmlError &warning : warnings)
            errors << warning.toString();
    });

    loadWindow(engine);

    QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(errors.join('\n')));
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(window);
    // Some errors only show up when rendering, not when loading.
    QVERIFY(QTest::qWaitForWindowExposed(window));
    QVERIFY(!window->grabWindow().isNull());

    QCOMPARE(window->title(), QStringLiteral("SchachAnalyse"));
    QCOMPARE(window->minimumSize(), QSize(480, 640));
    QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
}

QTEST_MAIN(TestWindow)
#include "tst_window.moc"
