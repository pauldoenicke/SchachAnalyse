// SPDX-License-Identifier: GPL-3.0-or-later
// The whole way from PGN to accuracy with the real Stockfish. Its values differ a little from run to run, so
// only results with a clear margin are checked.
#include "analysis_setup.h"

#include <QFile>
#include <QStandardPaths>

class TestOperaGame : public QObject
{
    Q_OBJECT

private slots:
    void analyzesOperaGame();
};

void TestOperaGame::analyzesOperaGame()
{
    QStandardPaths::setTestModeEnabled(true);
    QFile file(":/games/opera.pgn");
    QVERIFY(file.open(QIODevice::ReadOnly));
    AnalysisSetup setup(STOCKFISH_PROGRAM);
    setup.analysis.setLevel(GameAnalysis::Fast);
    setup.session.setGame(gameFromPgn(file.readAll()));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished, 60'000));
    QCOMPARE(setup.starts, 1);

    const auto classOf = [&](int move, bool white) { return setup.move(2 * move - (white ? 1 : 0)).moveClass; };
    QCOMPARE(classOf(1, true), MoveEvaluation::Theory);
    QCOMPARE(classOf(3, false), MoveEvaluation::Theory); // 3... Bg4
    // 9... b5 loses, and the knight takes it although a pawn protects it.
    const QList bad{MoveEvaluation::Inaccuracy, MoveEvaluation::Mistake, MoveEvaluation::Blunder};
    QVERIFY(bad.contains(classOf(9, false)));
    QCOMPARE(classOf(10, true), MoveEvaluation::Brilliant);
    // 13. Rxd7 only trades.
    QVERIFY(classOf(13, true) != MoveEvaluation::Brilliant);
    // 16. Qb8+ gives the queen for a forced mate.
    QCOMPARE(setup.move(31).scoreText, "M1");
    QCOMPARE(setup.move(31).loss, 0.0);
    QCOMPARE(setup.move(33).scoreText, "M0");
    QCOMPARE(setup.move(33).bestMove, "Td8#");

    QVERIFY(setup.analysis.whiteAccuracy() > 80);
    QVERIFY(setup.analysis.blackAccuracy() < setup.analysis.whiteAccuracy() - 5);
    setup.session.goToEnd();
    QVERIFY(QTest::qWaitFor([&] { return setup.analysis.openingCode() == "C41"; }));
}

QTEST_GUILESS_MAIN(TestOperaGame)
#include "tst_opera_game.moc"
