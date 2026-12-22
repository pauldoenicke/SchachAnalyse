// SPDX-License-Identifier: GPL-3.0-or-later
#include "../position_from_fen.h"

#include "core/notation/uci.h"

#include <QTest>

using namespace core;

class TestUci : public QObject
{
    Q_OBJECT

private slots:
    void writesAndReads();
    void rejects_data();
    void rejects();
};

void TestUci::writesAndReads()
{
    const Move castling{Square::at(4, 0), Square::at(6, 0)};
    QCOMPARE(writeUci(castling), std::string("e1g1"));
    QVERIFY(readUci(positionFromFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1"), "e1g1") == castling);

    const Move promotion{Square::at(0, 6), Square::at(0, 7), PieceType::Knight};
    QCOMPARE(writeUci(promotion), std::string("a7a8n"));
    QVERIFY(readUci(positionFromFen("7k/P7/8/8/8/8/8/K7 w - - 0 1"), "a7a8n") == promotion);
}

void TestUci::rejects_data()
{
    QTest::addColumn<QByteArray>("text");
    for (const char *text : {"", "e2", "e2e5", "e7e5", "e2e4q", "E2E4", "e2e4 ", "i2i4", "0000", "Nf3"})
        QTest::newRow(*text ? text : "leer") << QByteArray(text);
}

void TestUci::rejects()
{
    QFETCH(QByteArray, text);
    QVERIFY(!readUci(Position(), text.toStdString()));
}

QTEST_APPLESS_MAIN(TestUci)
#include "tst_uci.moc"
