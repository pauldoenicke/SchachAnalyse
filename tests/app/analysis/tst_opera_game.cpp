// SPDX-License-Identifier: GPL-3.0-or-later
// The whole way from PGN to accuracy with the real Stockfish. The result is the same on every device, so it is
// checked exactly. It changes with another version of Stockfish or another number of nodes.
#include "analysis_setup.h"

#include <QFile>
#include <QStandardPaths>

class TestOperaGame : public QObject
{
    Q_OBJECT

private slots:
    void analyzesOperaGame();
    void isTheSameEverywhere();

private:
    std::unique_ptr<AnalysisSetup> setup_;
};

void TestOperaGame::analyzesOperaGame()
{
    QStandardPaths::setTestModeEnabled(true);
    QFile file(":/games/opera.pgn");
    QVERIFY(file.open(QIODevice::ReadOnly));
    setup_ = std::make_unique<AnalysisSetup>(STOCKFISH_PROGRAM);
    AnalysisSetup &setup = *setup_;
    setup.useEngines(2);
    setup.analysis.setLevel(GameAnalysis::Fast);
    setup.session.setGame(gameFromPgn(file.readAll()));
    setup.analysis.start();
    QVERIFY(setup.waitFor(GameAnalysis::Finished, 60'000));
    QCOMPARE(setup.starts, 2);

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

void TestOperaGame::isTheSameEverywhere()
{
    // One letter for each class, in the order of the enum: theory, brilliant, great, best, excellent, good,
    // inaccuracy, mistake, miss, blunder
    const QString letters = "TBGbegimMX";
    QString classes;
    for (int row = 1; row < setup_->analysis.positionCount(); ++row)
        classes += letters.at(setup_->move(row).moveClass);
    QCOMPARE(classes, "TTTTTTTibbemGbgbbmBibebebeGebbBbb");
    QCOMPARE(QString::number(setup_->analysis.whiteAccuracy(), 'f', 6), "87.548235");
    QCOMPARE(QString::number(setup_->analysis.blackAccuracy(), 'f', 6), "72.781415");
}

QTEST_GUILESS_MAIN(TestOperaGame)
#include "tst_opera_game.moc"
