// SPDX-License-Identifier: GPL-3.0-or-later
// Normal operation and failures against our own test engine.
#include "engine/uci/process_channel.h"
#include "engine/uci/uci_engine.h"
#include "search_log.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QtEndian>

using namespace std::chrono_literals;

namespace {

UciSettings shortTimeouts()
{
    UciSettings settings;
    settings.startTimeout = 300ms;
    settings.replyTimeout = 300ms;
    return settings;
}

std::unique_ptr<UciEngine> engineWith(const QString &program, const QStringList &arguments,
                                      const UciSettings &settings)
{
    return std::make_unique<UciEngine>(
        [=](QObject *parent) { return new ProcessChannel(program, arguments, parent); }, settings);
}

std::unique_ptr<UciEngine> testEngine(const QString &mode = {}, const UciSettings &settings = {})
{
    return engineWith(QStringLiteral(TEST_ENGINE), {mode}, settings);
}

bool waitForState(const Engine &engine, Engine::State state)
{
    return QTest::qWaitFor([&] { return engine.state() == state; }, 10'000);
}

// An engine that is still being downloaded.
class LoadingChannel : public UciChannel
{
public:
    using UciChannel::UciChannel;
    void open() override {}
    void send(const QByteArray &) override {}
    void discard() override { deleteLater(); }
};

const SearchLimit timeLimit{{}, 100ms};

} // namespace

class TestUciEngine : public QObject
{
    Q_OBJECT

private slots:
    void starts();
    void searches();
    void searchesBeforeReady();
    void sendsCommands();
    void clampsOptions();
    void stops();
    void stopsBeforeReady();
    void replacesSearches();
    void ignoresRubbish();
    void rejectsMalformedPosition();
    void survivesRejectedPosition();
    void refusesWithoutStart();
    void reportsMissingProgram();
    void reportsUnstartableProgram();
    void reportsFailedStart_data();
    void reportsFailedStart();
    void explainsLargeMemoryPages();
    void readsMemoryPages();
    void reportsFailedSearch_data();
    void reportsFailedSearch();
    void stopsOverdueSearch();
    void forgetsBeforeCountingNodes();
    void failsWithoutEnoughNodes();
    void waitsForDownload();
    void restartsAfterCrash();
    void endsProcess_data();
    void endsProcess();
};

void TestUciEngine::starts()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    QCOMPARE(engine->state(), Engine::State::Stopped);
    engine->start();
    QCOMPARE(engine->state(), Engine::State::Starting);
    QVERIFY(waitForState(*engine, Engine::State::Ready));

    QCOMPARE(log.states, (QList{Engine::State::Starting, Engine::State::Ready}));
    QCOMPARE(engine->identity().name, "Testengine");
    QCOMPARE(engine->identity().version, "1.0 beta");
    QCOMPARE(engine->limits().threads.maximum, 8);
    QCOMPARE(engine->limits().hashMb.maximum, 1024);
    QCOMPARE(engine->limits().multiPv.maximum, 4);
}

void TestUciEngine::searches()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    QVERIFY(waitForState(*engine, Engine::State::Ready));

    const Engine::SearchId search = engine->analyze({}, timeLimit);
    QCOMPARE(engine->state(), Engine::State::Searching);
    QVERIFY(log.waitForEnd());

    QCOMPARE(engine->state(), Engine::State::Ready);
    QCOMPARE(log.updates.size(), 1);
    QCOMPARE(log.updates.constFirst().search, search);
    QCOMPARE(log.results.size(), 1);
    QCOMPARE(log.results.constFirst().search, search);
    QCOMPARE(log.results.constFirst().bestMove, "e2e4");
    const Analysis &analysis = log.results.constFirst().analysis;
    QCOMPARE(analysis.nodes, 1000u);
    QCOMPARE(analysis.nodesPerSecond, 50000u);
    QCOMPARE(analysis.variations.size(), 1);
    QVERIFY(analysis.variations.constFirst().score == Score(Centipawns{30}));
}

void TestUciEngine::searchesBeforeReady()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    const Engine::SearchId search = engine->analyze({}, timeLimit);
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.size(), 1);
    QCOMPARE(log.results.constFirst().search, search);
}

void TestUciEngine::sendsCommands()
{
    // "logs" echoes every command. The channel here collects them.
    QStringList commands;
    UciEngine engine([&commands](QObject *parent) {
        auto *channel = new ProcessChannel(QStringLiteral(TEST_ENGINE), {QStringLiteral("logs")}, parent);
        connect(channel, &UciChannel::lineReceived, channel, [&commands](const QString &line) {
            if (line.startsWith(u"setoption") || line.startsWith(u"position") || line.startsWith(u"go"))
                commands << line;
        });
        return channel;
    });
    const SearchLog log(&engine);
    engine.start();
    engine.setOptions({2, 64, 3});
    engine.analyze({.moves = {"e2e4", "e7e5"}}, {.depth = 12, .time = 100ms});
    QVERIFY(log.waitForEnd());
    engine.analyze({}, timeLimit);
    QVERIFY(log.waitForEnd(2));

    const QString position = "position fen " + Position().fen;
    QCOMPARE(commands, (QStringList{"setoption name Threads value 2", "setoption name Hash value 64",
                                    "setoption name MultiPV value 3", position + " moves e2e4 e7e5",
                                    "go depth 12 movetime 100", position, "go depth 245 movetime 100"}));
}

void TestUciEngine::clampsOptions()
{
    const EngineLimits limits{{1, 8}, {16, 1024}, {1, 4}};
    QCOMPARE(clampOptions({64, 1, 0}, limits), (EngineOptions{8, 16, 1}));

    UciSettings settings;
    settings.maximumHashMb = 512;
    const auto engine = testEngine({}, settings);
    engine->start();
    QVERIFY(waitForState(*engine, Engine::State::Ready));
    QCOMPARE(engine->limits().hashMb.maximum, 512);
}

void TestUciEngine::stops()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    const Engine::SearchId search = engine->analyze({});
    QVERIFY(QTest::qWaitFor([&] { return !log.updates.isEmpty(); }));
    QVERIFY(log.results.isEmpty());

    engine->stop();
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.constFirst().search, search);
    QVERIFY(log.results.constFirst().analysis.variations.constFirst().score == Score(Centipawns{31}));

    // Nothing happens without a search.
    engine->stop();
    QCOMPARE(engine->state(), Engine::State::Ready);
}

void TestUciEngine::stopsBeforeReady()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    const Engine::SearchId search = engine->analyze({});
    engine->stop();
    QVERIFY(log.results.isEmpty());
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.constFirst().search, search);
    QVERIFY(log.results.constFirst().analysis.variations.isEmpty());
    QVERIFY(waitForState(*engine, Engine::State::Ready));
}

void TestUciEngine::replacesSearches()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    QVERIFY(waitForState(*engine, Engine::State::Ready));

    Engine::SearchId last = 0;
    bool onlyLast = true;
    connect(engine.get(), &Engine::updated, this,
            [&](Engine::SearchId search) { onlyLast = onlyLast && search == last; });
    for (int i = 0; i < 200; ++i) {
        last = engine->analyze({});
        // Sometimes the next one follows at once, sometimes only while the engine is searching.
        if (i % 3 == 0)
            QTest::qWait(1);
    }
    QVERIFY(QTest::qWaitFor([&] { return !log.updates.isEmpty() && log.updates.constLast().search == last; }));
    engine->stop();
    QVERIFY(log.waitForEnd());

    QCOMPARE(log.results.size(), 1);
    QCOMPARE(log.results.constFirst().search, last);
    QVERIFY(log.failures.isEmpty());
    QVERIFY(onlyLast);
    // The depth is the number of the search in the test engine. If anything arrived from an old
    // search, two depths would share a number or the depth would drop.
    for (qsizetype i = 1; i < log.updates.size(); ++i) {
        const auto &before = log.updates.at(i - 1);
        const auto &after = log.updates.at(i);
        QVERIFY(before.search <= after.search);
        QCOMPARE(before.search == after.search, before.analysis.depth == after.analysis.depth);
    }
}

void TestUciEngine::ignoresRubbish()
{
    const auto engine = testEngine("rubbish");
    const SearchLog log(engine.get());
    engine->start();
    engine->analyze({}, timeLimit);
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.size(), 1);
    QCOMPARE(log.updates.size(), 1);
    QCOMPARE(log.updates.constFirst().analysis.depth, 1);
}

void TestUciEngine::rejectsMalformedPosition()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    QVERIFY(waitForState(*engine, Engine::State::Ready));
    engine->analyze({});
    QVERIFY(QTest::qWaitFor([&] { return !log.updates.isEmpty(); }));

    const Engine::SearchId search = engine->analyze({Position().fen + "\nquit", {}});
    QVERIFY(log.failures.isEmpty()); // not before the number has been returned
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.failures.constFirst().search, search);
    QCOMPARE(log.failures.constFirst().error.code, EngineError::Code::InvalidPosition);

    // The old search is aborted, the engine stays usable.
    const Engine::SearchId next = engine->analyze({}, timeLimit);
    QVERIFY(log.waitForEnd(2));
    QCOMPARE(log.results.size(), 1);
    QCOMPARE(log.results.constFirst().search, next);
}

void TestUciEngine::survivesRejectedPosition()
{
    // Stockfish 19 exits on an impossible move.
    const Position illegal{Position().fen, {"a1a1"}};
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->start();
    const Engine::SearchId search = engine->analyze(illegal);
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.failures.size(), 1);
    QCOMPARE(log.failures.constFirst().search, search);
    QCOMPARE(log.failures.constFirst().error.code, EngineError::Code::InvalidPosition);
    QVERIFY(log.failures.constFirst().error.details.contains("Illegal move"));

    engine->analyze({}, timeLimit);
    QVERIFY(log.waitForEnd(2));
    QCOMPARE(log.results.size(), 1);

    // Also if the next search is already waiting.
    engine->analyze(illegal);
    const Engine::SearchId next = engine->analyze({}, timeLimit);
    QVERIFY(log.waitForEnd(3));
    QCOMPARE(log.results.constLast().search, next);
    QVERIFY(!log.states.contains(Engine::State::Failed));
}

void TestUciEngine::refusesWithoutStart()
{
    const auto engine = testEngine();
    const SearchLog log(engine.get());
    engine->analyze({});
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.failures.constFirst().error.code, EngineError::Code::NotRunning);
}

void TestUciEngine::reportsMissingProgram()
{
    const auto engine = engineWith("/does/not/exist", {}, {});
    const SearchLog log(engine.get());
    engine->start();
    QCOMPARE(engine->state(), Engine::State::Starting);
    engine->analyze({});
    QVERIFY(waitForState(*engine, Engine::State::Failed));
    QCOMPARE(engine->error().code, EngineError::Code::ProgramMissing);
    QCOMPARE(log.failures.size(), 1);
    QCOMPARE(log.failures.constFirst().error.code, EngineError::Code::ProgramMissing);
}

void TestUciEngine::reportsUnstartableProgram()
{
    QTemporaryFile file;
    QVERIFY(file.open());
    file.write("not a program");
    file.close();
    const auto engine = engineWith(file.fileName(), {}, {});
    engine->start();
    QVERIFY(waitForState(*engine, Engine::State::Failed));
    QCOMPARE(engine->error().code, EngineError::Code::ProgramNotStartable);
}

void TestUciEngine::reportsFailedStart_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<EngineError::Code>("code");
    QTest::newRow("no reply") << "silent" << EngineError::Code::NotResponding;
    QTest::newRow("exits immediately") << "exits-at-start" << EngineError::Code::Crashed;
}

void TestUciEngine::reportsFailedStart()
{
    QFETCH(QString, mode);
    QFETCH(EngineError::Code, code);
    const auto engine = testEngine(mode, shortTimeouts());
    const SearchLog log(engine.get());
    engine->start();
    engine->analyze({});
    QVERIFY(waitForState(*engine, Engine::State::Failed));
    QCOMPARE(engine->error().code, code);
    QCOMPARE(log.failures.size(), 1);
}

// As on Android devices with pages of 16 KB. The program for the tests is aligned to 4 KB, like the official Stockfish.
void TestUciEngine::explainsLargeMemoryPages()
{
#ifndef Q_OS_LINUX
    QSKIP("Only programs for Linux and Android have this property.");
#endif
    for (const auto &[pageSize, mode, code] : {std::tuple(16384, "exits-at-start", EngineError::Code::NotForThisDevice),
                                               std::tuple(4096, "exits-at-start", EngineError::Code::Crashed),
                                               // It has started nevertheless, so the reason is another one.
                                               std::tuple(16384, "crashes", EngineError::Code::Crashed)}) {
        UciEngine engine([pageSize, mode](QObject *parent) {
            return new ProcessChannel(QStringLiteral(TEST_ENGINE), {QString::fromLatin1(mode)}, parent, pageSize);
        }, shortTimeouts());
        engine.start();
        engine.analyze({});
        QVERIFY(waitForState(engine, Engine::State::Failed));
        QCOMPARE(engine.error().code, code);
    }
}

void TestUciEngine::readsMemoryPages()
{
    QTemporaryDir folder;
    // Header, one segment that is not loaded, and one that is
    const auto program = [&folder](quint64 alignment) {
        QByteArray content(64 + 2 * 56, '\0');
        content.replace(0, 6, "\x7f" "ELF\x02\x01");
        qToLittleEndian<quint64>(64, content.data() + 32);
        qToLittleEndian<quint16>(56, content.data() + 54);
        qToLittleEndian<quint16>(2, content.data() + 56);
        qToLittleEndian<quint32>(4, content.data() + 64);
        qToLittleEndian<quint64>(4, content.data() + 64 + 48);
        qToLittleEndian<quint32>(1, content.data() + 64 + 56);
        qToLittleEndian<quint64>(alignment, content.data() + 64 + 56 + 48);
        QFile file(folder.filePath("program"));
        if (file.open(QIODevice::WriteOnly))
            file.write(content);
        return file.fileName();
    };
    QVERIFY(fitsMemoryPages(program(4096), 4096));
    QVERIFY(!fitsMemoryPages(program(4096), 16384));
    QVERIFY(fitsMemoryPages(program(16384), 16384));
    QVERIFY(fitsMemoryPages(program(65536), 16384));
    // Nothing is claimed about anything else.
    QVERIFY(fitsMemoryPages("/does/not/exist", 16384));
    QFile file(program(4096));
    for (const int size : {0, 10, 64, 100, 170}) {
        QVERIFY(file.resize(size));
        QVERIFY(fitsMemoryPages(file.fileName(), 16384));
    }
    QVERIFY(memoryPageSize() >= 4096);
}

void TestUciEngine::reportsFailedSearch_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("stop");
    QTest::addColumn<EngineError::Code>("code");
    QTest::newRow("crash") << "crashes" << false << EngineError::Code::Crashed;
    QTest::newRow("crash in the middle of a line") << "half-line" << false << EngineError::Code::Crashed;
    QTest::newRow("hangs") << "hangs" << false << EngineError::Code::NotResponding;
    QTest::newRow("hangs on stop") << "ignores-stop" << true << EngineError::Code::NotResponding;
}

void TestUciEngine::reportsFailedSearch()
{
    QFETCH(QString, mode);
    QFETCH(bool, stop);
    QFETCH(EngineError::Code, code);
    const auto engine = testEngine(mode, shortTimeouts());
    const SearchLog log(engine.get());
    engine->start();
    const Engine::SearchId search = engine->analyze({});
    if (stop) {
        QVERIFY(QTest::qWaitFor([&] { return !log.updates.isEmpty(); }));
        engine->stop();
    }
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.failures.size(), 1);
    QCOMPARE(log.failures.constFirst().search, search);
    QCOMPARE(log.failures.constFirst().error.code, code);
    QCOMPARE(engine->state(), Engine::State::Failed);
    for (const auto &update : log.updates)
        QCOMPARE(update.analysis.depth, 1);
}

void TestUciEngine::stopsOverdueSearch()
{
    const auto engine = testEngine("ignores-time", shortTimeouts());
    const SearchLog log(engine.get());
    engine->start();
    engine->analyze({}, timeLimit);
    QVERIFY(log.waitForEnd());
    QCOMPARE(log.results.size(), 1);
}

void TestUciEngine::forgetsBeforeCountingNodes()
{
    QStringList sent;
    UciEngine engine([&](QObject *parent) {
        auto *channel = new ProcessChannel(QStringLiteral(TEST_ENGINE), {"logs"}, parent);
        connect(channel, &UciChannel::lineReceived, this, [&](const QString &line) {
            if (line.startsWith("ucinewgame") || line.startsWith("position") || line.startsWith("go"))
                sent << line;
        });
        return channel;
    });
    const SearchLog log(&engine);
    engine.start();
    engine.analyze({"8/8/8/8/8/8/8/8 w - - 0 1", {}}, {.nodes = 5000});
    QVERIFY(log.waitForEnd());
    engine.analyze({"8/8/8/8/8/8/8/8 w - - 0 1", {}}, timeLimit);
    QVERIFY(log.waitForEnd(2));
    QCOMPARE(sent, QStringList({"ucinewgame", "position fen 8/8/8/8/8/8/8/8 w - - 0 1", "go depth 245 nodes 5000",
                                "position fen 8/8/8/8/8/8/8/8 w - - 0 1", "go depth 245 movetime 100"}));
}

// It still answers, but never gets there. The result until then would depend on the device.
void TestUciEngine::failsWithoutEnoughNodes()
{
    const auto engine = testEngine("ignores-time", shortTimeouts());
    const SearchLog log(engine.get());
    engine->start();
    QVERIFY(waitForState(*engine, Engine::State::Ready));
    QElapsedTimer timer;
    timer.start();
    engine->analyze({}, {.nodes = 5'000}); // at least one second
    QVERIFY(log.waitForEnd());
    QVERIFY(timer.elapsed() >= 1000);
    QCOMPARE(log.results.size(), 0);
    QCOMPARE(log.failures.constFirst().error.code, EngineError::Code::NotResponding);
}

void TestUciEngine::waitsForDownload()
{
    QPointer<LoadingChannel> channel;
    UciEngine engine(
        [&channel](QObject *parent) {
            channel = new LoadingChannel(parent);
            return channel.data();
        },
        shortTimeouts());
    qint64 loaded = 0;
    connect(&engine, &Engine::loading, this, [&loaded](qint64 received) { loaded = received; });
    engine.start();

    // Altogether much slower than the time limit, but always with progress.
    for (int i = 1; i <= 10; ++i) {
        QTest::qWait(100);
        QCOMPARE(engine.state(), Engine::State::Starting);
        emit channel->loading(i, 20);
        QCOMPARE(loaded, i);
    }
    // Then the connection breaks.
    QVERIFY(waitForState(engine, Engine::State::Failed));
    QCOMPARE(engine.error().code, EngineError::Code::NotResponding);
}

void TestUciEngine::restartsAfterCrash()
{
    QString mode = "crashes";
    UciEngine engine([&mode](QObject *parent) {
        return new ProcessChannel(QStringLiteral(TEST_ENGINE), {mode}, parent);
    });
    const SearchLog log(&engine);
    engine.start();
    engine.analyze({});
    QVERIFY(waitForState(engine, Engine::State::Failed));
    mode.clear();
    engine.start();
    engine.analyze({}, timeLimit);
    QVERIFY(log.waitForEnd(2));
    QCOMPARE(log.results.size(), 1);
}

void TestUciEngine::endsProcess_data()
{
    QTest::addColumn<QString>("mode");
    QTest::newRow("responds") << "";
    QTest::newRow("hangs") << "hangs";
    QTest::newRow("ignores quit") << "ignores-quit";
}

void TestUciEngine::endsProcess()
{
    QFETCH(QString, mode);
    QProcess::ProcessState state = QProcess::NotRunning;
    QElapsedTimer timer;
    {
        UciEngine engine([&](QObject *parent) {
            auto *channel = new ProcessChannel(QStringLiteral(TEST_ENGINE), {mode}, parent);
            connect(channel->findChild<QProcess *>(), &QProcess::stateChanged, this,
                    [&state](QProcess::ProcessState now) { state = now; });
            return channel;
        });
        const SearchLog log(&engine);
        engine.start();
        engine.analyze({});
        QVERIFY(QTest::qWaitFor([&] { return !log.updates.isEmpty(); }));
        QCOMPARE(state, QProcess::Running);
        timer.start();
    }
    QCOMPARE(state, QProcess::NotRunning);
    QVERIFY(timer.elapsed() < 3000);
}

QTEST_GUILESS_MAIN(TestUciEngine)
#include "tst_uci_engine.moc"
