// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/position_check.h"

#include <QTest>

class TestPositionCheck : public QObject
{
    Q_OBJECT

private slots:
    void accepts_data();
    void accepts();
    void rejects_data();
    void rejects();
};

void TestPositionCheck::accepts_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QStringList>("moves");

    QTest::newRow("start position") << Position().fen << QStringList();
    QTest::newRow("moves") << Position().fen << QStringList{"e2e4", "a7a8q", "e1g1"};
    QTest::newRow("en passant")
        << "rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3" << QStringList();
    QTest::newRow("no castling") << "8/8/8/8/8/4k3/4p3/4K3 b - - 99 1234" << QStringList();
    QTest::newRow("partial castling") << "r3k3/8/8/8/8/8/8/4K2R w Kq - 0 1" << QStringList();
}

void TestPositionCheck::accepts()
{
    QFETCH(QString, fen);
    QFETCH(QStringList, moves);
    QCOMPARE(positionProblem({fen, moves}), std::nullopt);
}

void TestPositionCheck::rejects_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<QStringList>("moves");

    const QString start = Position().fen;
    const QStringList none;
    QTest::newRow("empty") << "" << none;
    QTest::newRow("trailing line break") << start + "\n" << none;
    QTest::newRow("line break with command") << start + "\nquit" << none;
    QTest::newRow("carriage return") << start + "\r" << none;
    QTest::newRow("line breaks instead of spaces") << QString(start).replace(' ', '\n') << none;
    QTest::newRow("moves in the FEN") << start + " moves e2e4" << none;
    QTest::newRow("seven ranks") << "pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" << none;
    QTest::newRow("nine squares") << "9/8/8/8/8/8/8/8 w - - 0 1" << none;
    QTest::newRow("seven squares") << "7/8/8/8/8/8/8/8 w - - 0 1" << none;
    QTest::newRow("rank too long") << "p8/8/8/8/8/8/8/8 w - - 0 1" << none;
    QTest::newRow("wrong color") << "8/8/8/8/8/8/8/8 x - - 0 1" << none;
    QTest::newRow("empty castling") << "8/8/8/8/8/8/8/8 w  - 0 1" << none;
    QTest::newRow("no counters") << "8/8/8/8/8/8/8/8 w - -" << none;
    QTest::newRow("negative counter") << "8/8/8/8/8/8/8/8 w - - -1 1" << none;
    QTest::newRow("foreign digits") << QStringLiteral("8/8/8/8/8/8/8/8 w - - ٣ 1") << none;
    QTest::newRow("move with line break") << start << QStringList{"e2e4\n"};
    QTest::newRow("move with command") << start << QStringList{"e2e4 e7e5"};
    QTest::newRow("move in SAN") << start << QStringList{"Nf3"};
    QTest::newRow("null move") << start << QStringList{"0000"};
    QTest::newRow("promotion to king") << start << QStringList{"a7a8k"};
    QTest::newRow("empty move") << start << QStringList{""};
}

void TestPositionCheck::rejects()
{
    QFETCH(QString, fen);
    QFETCH(QStringList, moves);
    QVERIFY(positionProblem({fen, moves}).has_value());
}

QTEST_APPLESS_MAIN(TestPositionCheck)
#include "tst_position_check.moc"
