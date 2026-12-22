// SPDX-License-Identifier: GPL-3.0-or-later
// The app must find the bundled Stockfish from its own folder.
#include "engine/create_engine.h"
#include "search_log.h"

class TestCreateEngine : public QObject
{
    Q_OBJECT

private slots:
    void choosesVariant();
    void findsStockfish();
    void switchesEngine();
};

void TestCreateEngine::choosesVariant()
{
    const QList<EngineVariant> variants{{"lite", 1}, {"full", 2}};
    QCOMPARE(chooseVariant(variants, "full").id, "full");
    QCOMPARE(chooseVariant(variants, "lite").id, "lite");
    QCOMPARE(chooseVariant(variants, "removed").id, "lite");
    QCOMPARE(chooseVariant(variants, "").id, "lite");

    QCOMPARE(engineVariants().size(), 1);
    QCOMPARE(engineVariants().constFirst().downloadSize, 0);
}

void TestCreateEngine::findsStockfish()
{
    const std::unique_ptr<Engine> engine = createEngine();
    engine->start();
    QVERIFY(QTest::qWaitFor([&] { return engine->state() != Engine::State::Starting; }, 20'000));
    QVERIFY2(engine->state() == Engine::State::Ready, qPrintable(engine->error().details));
    QCOMPARE(engine->identity().name, "Stockfish");
}

void TestCreateEngine::switchesEngine()
{
    std::unique_ptr<Engine> engine = createEngine(engineVariants().constFirst().id);
    const SearchLog oldLog(engine.get());
    engine->start();
    engine->analyze({});
    QVERIFY(QTest::qWaitFor([&] { return !oldLog.updates.isEmpty(); }, 20'000));
    const qsizetype oldUpdates = oldLog.updates.size();

    engine = createEngine("unknown");
    const SearchLog log(engine.get());
    engine->start();
    engine->analyze({}, {.depth = 8});
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.size(), 1);
    QCOMPARE(oldLog.updates.size(), oldUpdates);
    QVERIFY(oldLog.results.isEmpty());
    QVERIFY(oldLog.failures.isEmpty());
}

QTEST_GUILESS_MAIN(TestCreateEngine)
#include "tst_create_engine.moc"
