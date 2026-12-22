// SPDX-License-Identifier: GPL-3.0-or-later
#include "anwendung.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTest>

class TestFenster : public QObject
{
    Q_OBJECT

private slots:
    void version();
    void laedtOhneQmlFehler();
};

void TestFenster::version()
{
    benenneAnwendung();
    QCOMPARE(QCoreApplication::applicationVersion(), QStringLiteral(ERWARTETE_VERSION));
}

void TestFenster::laedtOhneQmlFehler()
{
    QQmlApplicationEngine engine;
    QStringList fehler;
    connect(&engine, &QQmlEngine::warnings, this, [&fehler](const QList<QQmlError> &warnungen) {
        for (const QQmlError &warnung : warnungen)
            fehler << warnung.toString();
    });

    ladeFenster(engine);

    QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(fehler.join('\n')));
    auto *fenster = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QVERIFY(fenster);
    // Erst beim Zeichnen zeigen sich Fehler, die das Laden allein nicht auslöst.
    QVERIFY(QTest::qWaitForWindowExposed(fenster));
    QVERIFY(!fenster->grabWindow().isNull());

    QCOMPARE(fenster->title(), QStringLiteral("SchachAnalyse"));
    QCOMPARE(fenster->minimumSize(), QSize(480, 640));
    QVERIFY2(fehler.isEmpty(), qPrintable(fehler.join('\n')));
}

QTEST_MAIN(TestFenster)
#include "tst_fenster.moc"
