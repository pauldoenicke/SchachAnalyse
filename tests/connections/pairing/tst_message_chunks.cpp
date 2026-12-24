// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/pairing/link.h"
#include "connections/pairing/message_chunks.h"

#include <QTest>

using namespace connections;

class TestMessageChunks : public QObject
{
    Q_OBJECT

private slots:
    void messagesStayComplete()
    {
        MessageReader reader(1'000'000);
        for (const qsizetype size : {0, 1, 1000, 65534, 65535, 65536, 131070, 131071, 1'000'000}) {
            QByteArray message(size, 'x');
            for (qsizetype i = 0; i < size; i += 1000)
                message[i] = char(i / 1000);
            const QList<QByteArray> chunks = splitMessage(message);
            for (qsizetype i = 0; i < chunks.size(); ++i) {
                QVERIFY(chunks[i].size() <= kLargestLinkMessage);
                QCOMPARE(reader.takeMessage(), std::nullopt);
                QVERIFY(reader.add(chunks[i]));
            }
            QCOMPARE(reader.takeMessage(), message);
        }
    }

    void nonsenseIsRefused()
    {
        const QByteArray full(65535, 'x');
        QVERIFY(!MessageReader(100).add(""));
        QVERIFY(!MessageReader(100).add("\2abc"));
        QVERIFY(!MessageReader(100).add(QByteArray(1, '\0') + QByteArray(101, 'x')));
        QVERIFY(!MessageReader(100'000'000).add("\1short"));
        QVERIFY(!MessageReader(100'000'000).add(QByteArray(1, '\0') + full + 'x'));
        MessageReader reader(100'000);
        QVERIFY(reader.add('\1' + full));
        QVERIFY(!reader.add('\1' + full));
    }
};

QTEST_GUILESS_MAIN(TestMessageChunks)
#include "tst_message_chunks.moc"
