// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/access/nickname.h"
#include "room/access/secret.h"

#include <QSet>
#include <QTest>

using namespace room;

class TestAccess : public QObject
{
    Q_OBJECT

private slots:
    void secretsDiffer();
    void checksForm();
    void comparesSecrets();
    void nicknames_data();
    void nicknames();
};

void TestAccess::secretsDiffer()
{
    QSet<QByteArray> secrets;
    QList<QSet<char>> digits(32);
    for (int i = 0; i < 1000; ++i) {
        const QByteArray secret = createSecret();
        QVERIFY(isSecret(secret));
        secrets.insert(secret);
        for (int place = 0; place < 32; ++place)
            digits[place].insert(secret[place]);
    }
    QCOMPARE(secrets.size(), 1000);
    for (const QSet<char> &atPlace : digits)
        QCOMPARE(atPlace.size(), 16);
}

void TestAccess::checksForm()
{
    const QByteArray secret(32, 'a');
    QVERIFY(isSecret(secret));
    QVERIFY(!isSecret({}));
    QVERIFY(!isSecret(secret.first(31)));
    QVERIFY(!isSecret(secret + 'a'));
    QVERIFY(!isSecret(secret.first(31) + 'g'));
    QVERIFY(!isSecret(secret.first(31) + 'A'));
}

void TestAccess::comparesSecrets()
{
    const QByteArray secret = createSecret();
    QVERIFY(isSameSecret(secret, QByteArray(secret)));
    QVERIFY(!isSameSecret(secret, {}));
    QVERIFY(!isSameSecret(secret, secret.first(31)));
    for (int place = 0; place < 32; ++place) {
        QByteArray other = secret;
        other[place] = other[place] == '0' ? '1' : '0';
        QVERIFY(!isSameSecret(secret, other));
    }
}

void TestAccess::nicknames_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("valid");
    QTest::newRow("simple") << "Anna" << true;
    QTest::newRow("space inside") << "Anna B." << true;
    QTest::newRow("umlaut") << QString::fromUtf8("Jürgen") << true;
    QTest::newRow("other script") << QString::fromUtf8("Анна") << true;
    QTest::newRow("emoji") << QString::fromUtf8("♞ 🐴") << true;
    QTest::newRow("longest") << QString(20, 'x') << true;
    QTest::newRow("longest with emoji") << QString::fromUtf8("🐴").repeated(20) << true;
    QTest::newRow("empty") << "" << false;
    QTest::newRow("only space") << " " << false;
    QTest::newRow("space at the end") << "Anna " << false;
    QTest::newRow("too long") << QString(21, 'x') << false;
    QTest::newRow("line break") << "An\nna" << false;
    QTest::newRow("null") << QString("An") + QChar(0) + "na" << false;
    QTest::newRow("other direction") << QString::fromUtf8("An\u202Ena") << false;
    QTest::newRow("invisible") << QString::fromUtf8("An\u200Bna") << false;
    QTest::newRow("only a mark") << QString::fromUtf8("\u0301") << false;
    QTest::newRow("half a character") << QString("An") + QChar(0xD800) << false;
}

void TestAccess::nicknames()
{
    QFETCH(QString, name);
    QTEST(isNickname(name), "valid");
}

QTEST_APPLESS_MAIN(TestAccess)
#include "tst_access.moc"
