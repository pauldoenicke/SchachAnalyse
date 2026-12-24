// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/base62.h"
#include "connections/exchange/text/text_envelope.h"
#include "tests/connections/example_data.h"

#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTest>

using namespace connections;
using namespace Qt::StringLiterals;

namespace {

const QDateTime expires = QDateTime::fromSecsSinceEpoch(1'800'000'000, QTimeZone::UTC);

QString invitation()
{
    return writeText(exampleOffer(), expires);
}

std::optional<TextProblem> problemOf(const QString &text)
{
    const auto result = readOfferText(text);
    const TextProblem *problem = std::get_if<TextProblem>(&result);
    return problem ? std::optional(*problem) : std::nullopt;
}

} // namespace

class TestText : public QObject
{
    Q_OBJECT

private slots:
    void base62HoldsAllBytes()
    {
        QRandomGenerator random(1);
        for (int size = 0; size < 40; ++size) {
            QByteArray bytes(size, '\xff');
            QCOMPARE(fromBase62(toBase62(bytes)), bytes);
            for (char &byte : bytes)
                byte = char(random.bounded(256));
            QCOMPARE(fromBase62(toBase62(bytes)), bytes);
        }
    }

    void base62RefusesWhatItDoesNotWrite()
    {
        // One byte is at most 47, eight bytes at most LygHa16AHYF.
        for (const char *text : {"1", "1234", "48", "zz", "LygHa16AHYG", "zzzzzzzzzzz", "0-", "0 "})
            QCOMPARE(fromBase62(text), std::nullopt);
        QCOMPARE(fromBase62("LygHa16AHYF"), QByteArray(8, '\xff'));
    }

    void textContainsEverything()
    {
        const auto offer = std::get<TextContent<Offer>>(readOfferText(invitation()));
        QCOMPARE(offer.data, exampleOffer());
        QCOMPARE(offer.expires, expires);
        const auto answer = std::get<TextContent<Answer>>(readAnswerText(writeText(exampleAnswer(), expires)));
        QCOMPARE(answer.data, exampleAnswer());
        QCOMPARE(answer.expires, expires);
    }

    // It has to fit into a message without a "read more", and into a QR code that a phone can read.
    void textIsShort()
    {
        qInfo("Invitation: %lld characters, answer: %lld", qlonglong(invitation().size()),
              qlonglong(writeText(exampleAnswer(), expires).size()));
        QVERIFY(invitation().size() <= 200);
        static const QRegularExpression simple(u"^[A-Za-z0-9]+$"_s);
        QVERIFY(simple.match(invitation()).hasMatch());
    }

    void surroundingsDoNotMatter_data()
    {
        QTest::addColumn<QString>("text");
        const QString text = invitation();
        QTest::newRow("words around it") << u"Hallo Ben, hier die Einladung: "_s + text + u" Bis gleich!"_s;
        QTest::newRow("no space before it") << u"Einladung"_s + text;
        QTest::newRow("emoji") << u"♟️"_s + text + u"👍"_s;
        QString lines = text;
        for (qsizetype i = 60; i < lines.size(); i += 63)
            lines.insert(i, u"\r\n "_s);
        QTest::newRow("line breaks") << lines;
        QTest::newRow("quotation") << u"> "_s + lines.replace(u"\n"_s, u"\n> "_s);
        QTest::newRow("invisible characters") << QString(text).insert(3, QChar(0x200b)).insert(90, QChar(0xad));
        QTest::newRow("formatting") << u"**`"_s + text + u"`**"_s;
        QTest::newRow("another one before") << writeText(exampleAnswer(), expires) + u"\n"_s + text;
        QTest::newRow("a broken one before") << text.first(50) + u"\n"_s + text;
    }

    void surroundingsDoNotMatter()
    {
        QFETCH(QString, text);
        QCOMPARE(problemOf(text), std::nullopt);
    }

    void problemsAreNamed()
    {
        const QString text = invitation();
        QCOMPARE(problemOf(u""_s), TextProblem::NothingFound);
        QCOMPARE(problemOf(u"https://www.chess.com/play/online"_s), TextProblem::NothingFound);
        QCOMPARE(problemOf(QString(200'000, u'a')), TextProblem::NothingFound);
        for (qsizetype size = 9; size < text.size(); ++size)
            QCOMPARE(problemOf(text.first(size)), TextProblem::Incomplete);
        for (qsizetype i = 11; i < text.size(); ++i) {
            QString changed = text;
            changed[i] = changed[i] == u'a' ? u'b' : u'a';
            QCOMPARE(problemOf(changed), TextProblem::Damaged);
        }
        QCOMPARE(problemOf(writeText(exampleAnswer(), expires)), TextProblem::AnswerInsteadOfInvitation);
        QCOMPARE(std::get<TextProblem>(readAnswerText(text)), TextProblem::InvitationInsteadOfAnswer);
    }

    // Looking at every mark in a long text would keep the user interface busy.
    void fewMarksAreExamined()
    {
        const QString text = invitation();
        QCOMPARE(problemOf(QString(u"ChessRoomzz"_s).repeated(10) + text), std::nullopt);
        QCOMPARE(problemOf(QString(u"ChessRoomzz"_s).repeated(1000) + text), TextProblem::Damaged);
    }

    // The envelope never changes, so that an old app can say that it is too old.
    void otherVersionIsRecognized()
    {
        // Written by hand: 1 January 2027, version 2, "new"
        const QByteArray content = QByteArray::fromHex("6b36ec80" "02") + "new";
        const QByteArray code
            = toBase62(content + QCryptographicHash::hash(content, QCryptographicHash::Sha256).first(4));
        QCOMPARE(code.size(), 17);
        QCOMPARE(problemOf(u"ChessRoom0H"_s + QString::fromLatin1(code)), TextProblem::OtherVersion);
    }

    void randomTextsAreHarmless()
    {
        QRandomGenerator random(20261224);
        const QString original = invitation();
        for (int i = 0; i < 100'000; ++i) {
            QString text = original;
            for (int changes = random.bounded(1, 5); changes > 0; --changes) {
                const qsizetype position = random.bounded(text.size() + 1);
                switch (random.bounded(4)) {
                case 0: text.insert(position, QChar(random.bounded(0x10000))); break;
                case 1: text.remove(position, random.bounded(1, 30)); break;
                case 2: text.insert(position, original.mid(random.bounded(original.size()), random.bounded(60))); break;
                default: text.insert(position, u"ChessRoom"_s);
                }
            }
            const auto result = readOfferText(text);
            if (const auto *offer = std::get_if<TextContent<Offer>>(&result))
                QCOMPARE(offer->data, exampleOffer());
            readAnswerText(text);
        }
    }
};

QTEST_GUILESS_MAIN(TestText)
#include "tst_text.moc"
