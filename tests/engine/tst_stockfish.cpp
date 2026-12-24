// SPDX-License-Identifier: GPL-3.0-or-later
// The same checks for every implementation: process, library for iOS and worker for the browser.
#include "real_stockfish.h"
#include "search_log.h"

#include <QElapsedTimer>
#include <QSet>

using namespace std::chrono_literals;

namespace {

int centipawns(const Analysis &analysis)
{
    return std::get<Centipawns>(analysis.variations.constFirst().score).value;
}

// Everything except for the speed
QString text(const Analysis &analysis)
{
    QStringList parts{QString::number(analysis.depth), QString::number(analysis.nodes)};
    for (const Variation &variation : analysis.variations) {
        const Mate *mate = std::get_if<Mate>(&variation.score);
        parts << (mate ? QStringLiteral("mate %1").arg(mate->moves)
                       : QString::number(std::get<Centipawns>(variation.score).value));
        parts << variation.moves.join(' ');
    }
    return parts.join('|');
}

// One side is a queen up, with either side to move.
const QString whiteWinsWhiteToMove = QStringLiteral("4k3/pppp4/8/8/8/8/PPPP4/3QK3 w - - 0 1");
const QString whiteWinsBlackToMove = QStringLiteral("4k3/pppp4/8/8/8/8/PPPP4/3QK3 b - - 0 1");
const QString blackWinsWhiteToMove = QStringLiteral("3qk3/pppp4/8/8/8/8/PPPP4/4K3 w - - 0 1");
const QString blackWinsBlackToMove = QStringLiteral("3qk3/pppp4/8/8/8/8/PPPP4/4K3 b - - 0 1");

} // namespace

class TestStockfish : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void identifies();
    void findsMate_data();
    void findsMate();
    void knowsFinishedGames_data();
    void knowsFinishedGames();
    void findsOnlyGoodMove();
    void scoresForWhite_data();
    void scoresForWhite();
    void returnsSeveralVariations();
    void returnsFewerVariationsThanAsked();
    void respectsTime();
    void repeatsResults();
    void agreesOnEveryDevice();
    void stops();
    void stopsWhileSearchBegins();
    void replacesSearches();
    void appliesOptions();
    void survivesImpossiblePositions_data();
    void survivesImpossiblePositions();

private:
    std::unique_ptr<Engine> m_engine;
    std::unique_ptr<SearchLog> m_log;
};

void TestStockfish::initTestCase()
{
    if (!createRealStockfish())
        QSKIP("Built without Stockfish (BUNDLE_STOCKFISH=OFF).");
}

void TestStockfish::init()
{
    m_engine = createRealStockfish();
    m_log = std::make_unique<SearchLog>(m_engine.get());
    m_engine->start();
}

void TestStockfish::cleanup()
{
    if (m_engine && m_engine->state() == Engine::State::Failed)
        qWarning() << m_engine->error().details;
    m_engine.reset();
    m_log.reset();
}

void TestStockfish::identifies()
{
    QVERIFY(QTest::qWaitFor([&] { return m_engine->state() == Engine::State::Ready; }, 20'000));
    QCOMPARE(m_engine->identity().name, "Stockfish");
    QCOMPARE(m_engine->identity().version.section(' ', 0, 0), STOCKFISH_VERSION);
    QCOMPARE(m_engine->limits().multiPv.minimum, 1);
    QCOMPARE(m_engine->limits().multiPv.maximum, 256);
    QVERIFY(m_engine->limits().hashMb.maximum >= 256);
    QVERIFY(m_engine->limits().threads.maximum >= 1);
}

void TestStockfish::findsMate_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QStringList>("moves");
    QTest::addColumn<Mate>("mate");
    QTest::addColumn<QString>("bestMove");

    const QStringList none;
    QTest::newRow("back rank") << "6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1" << none << Mate{1, true} << "d1d8";
    QTest::newRow("back rank, Black") << "3r2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 0 1" << none << Mate{1, false} << "d8d1";
    QTest::newRow("fool's mate") << Position().fen << QStringList{"f2f3", "e7e5", "g2g4"} << Mate{1, false} << "d8h4";
    // One rook guards the seventh rank, the other one mates. Either can begin.
    QTest::newRow("ladder") << "7k/8/8/8/8/8/R7/1R4K1 w - - 0 1" << none << Mate{2, true} << "";
    QTest::newRow("ladder, gets mated") << "7k/R7/8/8/8/8/8/1R4K1 b - - 1 1" << none << Mate{1, true} << "";
}

void TestStockfish::findsMate()
{
    QFETCH(QString, fen);
    QFETCH(QStringList, moves);
    QFETCH(Mate, mate);
    QFETCH(QString, bestMove);

    m_engine->analyze({fen, moves}, {.depth = 12});
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.size(), 1);
    const auto &result = m_log->results.constFirst();
    QVERIFY(result.analysis.variations.constFirst().score == Score(mate));
    if (!bestMove.isEmpty())
        QCOMPARE(result.bestMove, bestMove);
}

void TestStockfish::knowsFinishedGames_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<Score>("score");
    QTest::newRow("White is mated")
        << "rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3" << Score(Mate{0, false});
    QTest::newRow("Black is mated") << "3R2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 1 1" << Score(Mate{0, true});
    QTest::newRow("stalemate") << "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1" << Score(Centipawns{0});
}

void TestStockfish::knowsFinishedGames()
{
    QFETCH(QString, fen);
    QFETCH(Score, score);
    // Unlimited, because there is nothing to search.
    m_engine->analyze({fen, {}});
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.size(), 1);
    const auto &result = m_log->results.constFirst();
    QCOMPARE(result.bestMove, QString());
    QCOMPARE(result.analysis.variations.size(), 1);
    QVERIFY(result.analysis.variations.constFirst().score == score);
    QVERIFY(result.analysis.variations.constFirst().moves.isEmpty());
}

void TestStockfish::findsOnlyGoodMove()
{
    // Only capturing the queen saves the position.
    m_engine->analyze({"4k3/8/8/3q4/4P3/8/8/4K3 w - - 0 1", {}}, {.depth = 12});
    QVERIFY(m_log->waitForEnd());
    const auto &result = m_log->results.constFirst();
    QCOMPARE(result.bestMove, "e4d5");
    QCOMPARE(result.analysis.variations.constFirst().moves.constFirst(), "e4d5");
    QVERIFY(result.analysis.nodes > 0);
    QCOMPARE(result.search, m_log->updates.constLast().search);
}

void TestStockfish::scoresForWhite_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<bool>("whiteWins");
    QTest::newRow("White ahead, White to move") << whiteWinsWhiteToMove << true;
    QTest::newRow("White ahead, Black to move") << whiteWinsBlackToMove << true;
    QTest::newRow("Black ahead, White to move") << blackWinsWhiteToMove << false;
    QTest::newRow("Black ahead, Black to move") << blackWinsBlackToMove << false;
}

void TestStockfish::scoresForWhite()
{
    QFETCH(QString, fen);
    QFETCH(bool, whiteWins);
    m_engine->analyze({fen, {}}, {.depth = 6});
    QVERIFY(m_log->waitForEnd());
    const int value = centipawns(m_log->results.constFirst().analysis);
    QVERIFY2(whiteWins ? value > 300 : value < -300, qPrintable(QString::number(value)));
}

void TestStockfish::returnsSeveralVariations()
{
    m_engine->setOptions({.multiPv = 3});
    m_engine->analyze({}, {.depth = 10});
    QVERIFY(m_log->waitForEnd());
    const Analysis &analysis = m_log->results.constFirst().analysis;
    QCOMPARE(analysis.depth, 10);
    QCOMPARE(analysis.variations.size(), 3);
    QSet<QString> firstMoves;
    int previous = std::numeric_limits<int>::max();
    for (const Variation &variation : analysis.variations) {
        firstMoves << variation.moves.constFirst();
        const int value = std::get<Centipawns>(variation.score).value;
        QVERIFY(value <= previous);
        previous = value;
    }
    QCOMPARE(firstMoves.size(), 3);
    for (const auto &update : m_log->updates)
        QCOMPARE(update.analysis.variations.size(), 3);
}

void TestStockfish::returnsFewerVariationsThanAsked()
{
    // The king has exactly three moves.
    m_engine->setOptions({.multiPv = 5});
    m_engine->analyze({"k7/8/8/8/8/8/7P/K7 b - - 0 1", {}}, {.depth = 8});
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.constFirst().analysis.variations.size(), 3);
}

void TestStockfish::respectsTime()
{
    QElapsedTimer timer;
    QVERIFY(QTest::qWaitFor([&] { return m_engine->state() == Engine::State::Ready; }, 20'000));
    timer.start();
    m_engine->analyze({}, {.time = 300ms});
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.size(), 1);
    QVERIFY2(timer.elapsed() >= 250 && timer.elapsed() < 5000, qPrintable(QString::number(timer.elapsed())));
}

// With a number of nodes, nothing from earlier searches may have an influence.
void TestStockfish::repeatsResults()
{
    const Position position{"r1bqkb1r/pp1npppp/2p2n2/6N1/3P4/8/PPP2PPP/R1BQKBNR w KQkq - 4 6", {}};
    const auto search = [&] {
        const qsizetype before = m_log->results.size();
        m_engine->setOptions({.multiPv = 2});
        m_engine->analyze(position, {.nodes = 50'000});
        return m_log->waitForEnd(int(before) + 1) ? text(m_log->results.constLast().analysis) : QString();
    };
    const QString first = search();
    QVERIFY(!first.isEmpty());

    // The same position, so that its results are still in the hash, and other options
    m_engine->setOptions({.hashMb = 32, .multiPv = 1});
    m_engine->analyze(position, {.depth = 14});
    QVERIFY(m_log->waitForEnd(2));
    QCOMPARE(search(), first);
    // In the middle of a search
    m_engine->analyze({});
    QTest::qWait(50);
    QCOMPARE(search(), first);
    m_engine = createRealStockfish();
    m_log = std::make_unique<SearchLog>(m_engine.get());
    m_engine->start();
    QCOMPARE(search(), first);
}

// The numbers must be the same for every processor and as program, library and WebAssembly. They only change
// with the version of Stockfish. Its small variant for the browser has another network.
void TestStockfish::agreesOnEveryDevice()
{
    m_engine->setOptions({.multiPv = 2});
    m_engine->analyze({"r2q1rk1/pp3ppp/2n1bn2/2bp2B1/3N4/2N5/PPP1BPPP/R2Q1RK1 w - - 0 11", {}}, {.nodes = 100'000});
    QVERIFY(m_log->waitForEnd());
    if (m_engine->identity().version.contains("Lite"))
        QSKIP("Another network");
    QCOMPARE(text(m_log->results.constFirst().analysis),
             "13|100072|-3|d4e6 f7e6 g1h1 d8d6 f2f3 a7a6 f3f4 c6d4|-4|d4b3");
}

void TestStockfish::stops()
{
    const Engine::SearchId search = m_engine->analyze({});
    QVERIFY(QTest::qWaitFor([&] { return m_log->updates.size() >= 5; }, 20'000));
    QTest::qWait(200);
    QVERIFY(m_log->results.isEmpty());
    m_engine->stop();
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.constFirst().search, search);
    QVERIFY(!m_log->results.constFirst().bestMove.isEmpty());
    QVERIFY(!m_log->results.constFirst().analysis.variations.isEmpty());

    const qsizetype updates = m_log->updates.size();
    QTest::qWait(100);
    QCOMPARE(m_log->updates.size(), updates);
}

void TestStockfish::stopsWhileSearchBegins()
{
    // Changing the hash takes a moment. A stop in this phase must not get lost, otherwise the
    // unlimited search would never end.
    QVERIFY(QTest::qWaitFor([&] { return m_engine->state() == Engine::State::Ready; }, 20'000));
    for (int i = 0; i < 40; ++i) {
        m_engine->setOptions({.hashMb = i % 2 ? 16 : 256});
        m_engine->analyze({});
        QTest::qSleep(i / 4);
        m_engine->stop();
        QVERIFY(m_log->waitForEnd(i + 1, 5000));
    }
    QCOMPARE(m_log->results.size(), 40);
}

void TestStockfish::replacesSearches()
{
    QHash<Engine::SearchId, bool> whiteWins;
    Engine::SearchId last = 0;
    bool onlyLast = true;
    connect(m_engine.get(), &Engine::updated, this,
            [&](Engine::SearchId search) { onlyLast = onlyLast && search == last; });
    for (int i = 0; i < 60; ++i) {
        const bool white = i % 2 == 0;
        last = m_engine->analyze({white ? whiteWinsBlackToMove : blackWinsBlackToMove, {}});
        whiteWins.insert(last, white);
        if (i % 3 == 0)
            QTest::qWait(5);
    }
    QVERIFY(QTest::qWaitFor(
        [&] { return !m_log->updates.isEmpty() && m_log->updates.constLast().search == last; }, 20'000));
    m_engine->stop();
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.size(), 1);
    QCOMPARE(m_log->results.constFirst().search, last);
    QVERIFY(onlyLast);
    // If a result arrived at the wrong search, the sign would not match.
    for (const auto &update : m_log->updates) {
        const Score &score = update.analysis.variations.constFirst().score;
        const bool white = std::holds_alternative<Mate>(score) ? std::get<Mate>(score).byWhite
                                                               : std::get<Centipawns>(score).value > 0;
        QCOMPARE(white, whiteWins.value(update.search));
    }
}

void TestStockfish::appliesOptions()
{
    m_engine->setOptions({2, 32, 2});
    m_engine->analyze({}, {.depth = 10});
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->results.constFirst().analysis.variations.size(), 2);

    m_engine->setOptions({1, 16, 1});
    m_engine->analyze({}, {.depth = 10});
    QVERIFY(m_log->waitForEnd(2));
    QCOMPARE(m_log->results.constLast().analysis.variations.size(), 1);
}

void TestStockfish::survivesImpossiblePositions_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QStringList>("moves");
    QTest::newRow("illegal move") << Position().fen << QStringList{"e2e5"};
    QTest::newRow("no kings") << "8/8/8/8/8/8/8/8 w - - 0 1" << QStringList();
    QTest::newRow("king can be captured") << "4k3/4Q3/8/8/8/8/8/4K3 w - - 0 1" << QStringList();
}

void TestStockfish::survivesImpossiblePositions()
{
    QFETCH(QString, fen);
    QFETCH(QStringList, moves);
    const Engine::SearchId search = m_engine->analyze({fen, moves});
    QVERIFY(m_log->waitForEnd());
    QCOMPARE(m_log->failures.size(), 1);
    QCOMPARE(m_log->failures.constFirst().search, search);
    QCOMPARE(m_log->failures.constFirst().error.code, EngineError::Code::InvalidPosition);

    m_engine->analyze({}, {.depth = 5});
    QVERIFY(m_log->waitForEnd(2));
    QCOMPARE(m_log->results.size(), 1);
}

QTEST_GUILESS_MAIN(TestStockfish)
#include "tst_stockfish.moc"
