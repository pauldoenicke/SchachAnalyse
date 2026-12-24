// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"

#include "core/rules/mating_material.h"

#include <QTest>

using namespace core;

class TestMatingMaterial : public QObject
{
    Q_OBJECT

private slots:
    void material_data();
    void material();
};

// The pieces of White decide, the pieces of Black can only help.
void TestMatingMaterial::material_data()
{
    QTest::addColumn<QString>("fen");
    QTest::addColumn<bool>("canMate");
    QTest::newRow("start") << "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" << true;
    QTest::newRow("king") << "4k3/pppp4/8/8/8/8/8/4K3 w - - 0 1" << false;
    QTest::newRow("pawn") << "4k3/8/8/8/8/8/P7/4K3 w - - 0 1" << true;
    QTest::newRow("rook") << "4k3/8/8/8/8/8/8/R3K3 w - - 0 1" << true;
    QTest::newRow("queen") << "4k3/8/8/8/8/8/8/Q3K3 w - - 0 1" << true;
    QTest::newRow("knight against queen") << "3qk3/8/8/8/8/8/8/N3K3 w - - 0 1" << false;
    QTest::newRow("knight against rook") << "3rk3/8/8/8/8/8/8/N3K3 w - - 0 1" << true;
    QTest::newRow("knight against pawn") << "4k3/p7/8/8/8/8/8/N3K3 w - - 0 1" << true;
    QTest::newRow("two knights") << "4k3/8/8/8/8/8/8/NN2K3 w - - 0 1" << true;
    QTest::newRow("knight and bishop") << "4k3/8/8/8/8/8/8/NB2K3 w - - 0 1" << true;
    QTest::newRow("bishop against rook") << "3rk3/8/8/8/8/8/8/B3K3 w - - 0 1" << false;
    QTest::newRow("bishop against knight") << "3nk3/8/8/8/8/8/8/B3K3 w - - 0 1" << true;
    QTest::newRow("bishop against pawn") << "4k3/p7/8/8/8/8/8/B3K3 w - - 0 1" << true;
    QTest::newRow("bishops on the same color") << "3bk3/8/8/8/8/8/8/B3K3 w - - 0 1" << false;
    QTest::newRow("bishops on both colors") << "2b1k3/8/8/8/8/8/8/B3K3 w - - 0 1" << true;
    QTest::newRow("both bishops") << "4k3/8/8/8/8/8/8/BB2K3 w - - 0 1" << true;
}

void TestMatingMaterial::material()
{
    QFETCH(QString, fen);
    QFETCH(bool, canMate);
    QCOMPARE(hasMatingMaterial(positionFromFen(fen.toStdString()), Color::White), canMate);
}

QTEST_APPLESS_MAIN(TestMatingMaterial)
#include "tst_mating_material.moc"
