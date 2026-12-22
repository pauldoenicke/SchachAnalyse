// SPDX-License-Identifier: GPL-3.0-or-later
// Without a usable network Stockfish would terminate the whole app.
#include "engine/embedded/embedded_engine.h"
#include "search_log.h"

#include <QTemporaryDir>

class TestEmbeddedEngine : public QObject
{
    Q_OBJECT

private slots:
    void reportsMissingNetwork();
    void reportsDamagedNetwork();
    void limitsMemory();
    void endsDuringSearch();
};

void TestEmbeddedEngine::reportsMissingNetwork()
{
    EmbeddedEngine engine("/does/not/exist/nn-1a298aa575a0.nnue");
    const SearchLog log(&engine);
    engine.start();
    engine.analyze({});
    QVERIFY(log.waitForEnd());
    QCOMPARE(engine.state(), Engine::State::Failed);
    QCOMPARE(log.failures.size(), 1);
    QCOMPARE(engine.error().code, EngineError::Code::ProgramMissing);
}

void TestEmbeddedEngine::reportsDamagedNetwork()
{
    const QTemporaryDir folder;
    QFile file(folder.filePath(QFileInfo(STOCKFISH_NET_FILE).fileName()));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("damaged");
    file.close();

    EmbeddedEngine engine(file.fileName());
    engine.start();
    QVERIFY(QTest::qWaitFor([&] { return engine.state() == Engine::State::Failed; }));
    QVERIFY(engine.error().details.contains("checksum"));
}

void TestEmbeddedEngine::limitsMemory()
{
    EmbeddedEngine engine(STOCKFISH_NET_FILE);
    const SearchLog log(&engine);
    engine.setOptions({100'000, 33'554'432, 1});
    engine.start();
    // Requested before Ready, the limits apply anyway.
    engine.analyze({}, {.depth = 1});
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.size(), 1);
    QCOMPARE(engine.limits().hashMb.maximum, 256);
    QCOMPARE(engine.limits().threads.maximum, QThread::idealThreadCount());
}

void TestEmbeddedEngine::endsDuringSearch()
{
    // Many variations, so that Stockfish still reports a lot while the engine is destroyed.
    for (int i = 0; i < 10; ++i) {
        EmbeddedEngine engine(STOCKFISH_NET_FILE);
        const SearchLog log(&engine);
        engine.setOptions({.multiPv = 20});
        engine.start();
        engine.analyze({});
        QVERIFY(QTest::qWaitFor([&] { return !log.updates.isEmpty(); }, 20'000));
    }
}

QTEST_GUILESS_MAIN(TestEmbeddedEngine)
#include "tst_embedded_engine.moc"
