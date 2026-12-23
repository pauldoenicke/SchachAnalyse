// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/accuracy.h"
#include "core/evaluation/expected_points.h"

#include <QTest>

#include <vector>

using namespace core;

class TestAccuracy : public QObject
{
    Q_OBJECT

private slots:
    void expectsPoints_data();
    void expectsPoints();
    void ratesMoves();
    void ratesGamesLikeLichess_data();
    void ratesGamesLikeLichess();
    void weighsLongGames();
    void needsMoves();
};

void TestAccuracy::expectsPoints_data()
{
    QTest::addColumn<Score>("score");
    QTest::addColumn<int>("rating");
    QTest::addColumn<double>("white");

    QTest::newRow("equal") << Score(Centipawns{0}) << 0 << 0.5;
    QTest::newRow("curve of Lichess") << Score(Centipawns{100}) << 0 << 0.5910;
    QTest::newRow("same curve at 2300") << Score(Centipawns{100}) << 2300 << 0.5910;
    QTest::newRow("weak players convert less") << Score(Centipawns{300}) << 1000 << 0.6457;
    QTest::newRow("not below the lowest slope") << Score(Centipawns{300}) << 100 << 0.6457;
    QTest::newRow("strong players convert more") << Score(Centipawns{300}) << 2800 << 0.7577;
    QTest::newRow("Black is better") << Score(Centipawns{-300}) << 1000 << 0.3543;
    QTest::newRow("mate for White") << Score(Mate{12, Color::White}) << 1000 << 1.0;
    QTest::newRow("mate for Black") << Score(Mate{1, Color::Black}) << 0 << 0.0;
    QTest::newRow("mate on the board") << Score(Mate{0, Color::White}) << 0 << 1.0;
}

void TestAccuracy::expectsPoints()
{
    QFETCH(Score, score);
    QFETCH(int, rating);
    QFETCH(double, white);
    const std::optional<int> known = rating ? std::optional(rating) : std::nullopt;
    QVERIFY(std::abs(expectedPoints(score, Color::White, known) - white) < 0.0001);
    QVERIFY(std::abs(expectedPoints(score, Color::Black, known) - (1 - white)) < 0.0001);
}

void TestAccuracy::ratesMoves()
{
    QCOMPARE(moveAccuracy(50, 50), 100.0);
    QCOMPARE(moveAccuracy(50, 80), 100.0);
    // The points of the fitted curve in the source code of Lichess, plus the bonus of one point
    QVERIFY(std::abs(moveAccuracy(50, 40) - 64.6) < 0.5);
    QVERIFY(std::abs(moveAccuracy(80, 40) - 15.9) < 0.5);
    QCOMPARE(moveAccuracy(100, 0), 0.0);
    // Advantages above ten pawns and mates count the same.
    QCOMPARE(winPercent(Centipawns{5000}), winPercent(Mate{3, Color::White}));
    QCOMPARE(winPercent(Centipawns{-1000}), winPercent(Mate{0, Color::Black}));
}

// The cases and tolerances of AccuracyPercentTest.scala in lila, commit a4c507b
void TestAccuracy::ratesGamesLikeLichess_data()
{
    QTest::addColumn<QList<int>>("scores");
    QTest::addColumn<bool>("whiteBegins");
    QTest::addColumn<double>("white");
    QTest::addColumn<double>("whiteTolerance");
    QTest::addColumn<double>("black");
    QTest::addColumn<double>("blackTolerance");

    const auto repeated = [](int times, const QList<int> &scores) {
        QList<int> all;
        for (int i = 0; i < times; ++i)
            all += scores;
        return all;
    };
    QTest::newRow("two good moves") << QList{15, 15} << true << 100. << 1. << 100. << 1.;
    QTest::newRow("White blunders first") << QList{-900, -900} << true << 10. << 5. << 100. << 1.;
    QTest::newRow("Black blunders first") << QList{15, 900} << true << 100. << 1. << 10. << 5.;
    QTest::newRow("both blunder first") << QList{-900, 0} << true << 10. << 5. << 10. << 5.;
    QTest::newRow("perfect") << repeated(20, {15}) << true << 100. << 1. << 100. << 1.;
    QTest::newRow("perfect, then White blunders") << repeated(20, {15}) + QList{-900} << true << 50. << 5. << 100. << 1.;
    QTest::newRow("perfect, then Black blunders") << repeated(21, {15}) + QList{900} << true << 100. << 1. << 50. << 5.;
    QTest::newRow("5 average moves") << repeated(5, {-50, 15}) << true << 76. << 8. << 76. << 8.;
    QTest::newRow("50 average moves") << repeated(50, {-50, 15}) << true << 76. << 8. << 76. << 8.;
    QTest::newRow("50 mediocre moves") << repeated(50, {-135, 15}) << true << 54. << 8. << 54. << 8.;
    QTest::newRow("50 terrible moves") << repeated(50, {-435, 15}) << true << 20. << 8. << 20. << 8.;
    QTest::newRow("Black begins, good") << QList{15, 15} << false << 100. << 1. << 100. << 1.;
    QTest::newRow("Black begins and blunders") << QList{900, 900} << false << 100. << 1. << 10. << 5.;
    QTest::newRow("Black begins, White blunders") << QList{15, -900} << false << 10. << 5. << 100. << 1.;
    QTest::newRow("Black begins, both blunder") << QList{900, 0} << false << 10. << 5. << 10. << 5.;
}

void TestAccuracy::ratesGamesLikeLichess()
{
    QFETCH(QList<int>, scores);
    QFETCH(bool, whiteBegins);
    QFETCH(double, white);
    QFETCH(double, whiteTolerance);
    QFETCH(double, black);
    QFETCH(double, blackTolerance);

    std::vector<double> chances{winPercent(Centipawns{15})};
    for (const int score : scores)
        chances.push_back(winPercent(Centipawns{score}));
    const GameAccuracy accuracy = gameAccuracy(chances, whiteBegins ? Color::White : Color::Black);
    QVERIFY2(std::abs(accuracy.white.value() - white) <= whiteTolerance, qPrintable(QString::number(*accuracy.white)));
    QVERIFY2(std::abs(accuracy.black.value() - black) <= blackTolerance, qPrintable(QString::number(*accuracy.black)));
}

// Lichess only tests even games, in which the weights hardly matter. These values come from a line by line
// translation of its source code to Python. With 100 moves, the window has its greatest size.
void TestAccuracy::weighsLongGames()
{
    std::vector<double> chances{winPercent(Centipawns{15})};
    for (int i = 1; i <= 100; ++i)
        chances.push_back(winPercent(Centipawns{i * i * 7 % 301 - 150}));
    const GameAccuracy accuracy = gameAccuracy(chances, Color::White);
    QCOMPARE(accuracy.white.value(), 82.48416389625322);
    QCOMPARE(accuracy.black.value(), 83.65284288045865);
}

void TestAccuracy::needsMoves()
{
    QVERIFY(!gameAccuracy({}, Color::White).white);
    const std::vector<double> start{50};
    QVERIFY(!gameAccuracy(start, Color::White).white);
    const std::vector<double> oneMove{50, 50};
    QCOMPARE(gameAccuracy(oneMove, Color::White).white, 100.0);
    QVERIFY(!gameAccuracy(oneMove, Color::White).black);
    QVERIFY(!gameAccuracy(oneMove, Color::Black).white);
}

QTEST_GUILESS_MAIN(TestAccuracy)
#include "tst_accuracy.moc"
