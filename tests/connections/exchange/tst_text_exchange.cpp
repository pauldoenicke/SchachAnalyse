// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/text_envelope.h"
#include "connections/exchange/text/text_exchange.h"
#include "tests/connections/example_data.h"

#include <QSignalSpy>
#include <QTest>

using namespace connections;
using namespace std::chrono_literals;

class TestTextExchange : public QObject
{
    Q_OBJECT

private slots:
    void playersPassOnTheTexts()
    {
        TextHostExchange host;
        TextGuestExchange guest;
        QSignalSpy invitation(&host, &TextHostExchange::invitationReady);
        QSignalSpy offered(&guest, &GuestExchange::offered);
        QSignalSpy answer(&guest, &TextGuestExchange::answerReady);
        QSignalSpy answered(&host, &HostExchange::answered);

        host.publish(exampleOffer(), 1h);
        QVERIFY(invitation.isEmpty());
        QVERIFY(invitation.wait());
        guest.fetch({});
        QCOMPARE(guest.enterInvitation(invitation[0][0].toString()), std::nullopt);
        QVERIFY(offered.isEmpty());
        QVERIFY(offered.wait());
        QCOMPARE(offered[0][0].value<Offer>(), exampleOffer());

        guest.reply(exampleAnswer());
        QVERIFY(answer.wait());
        // The player can choose the wrong text first.
        QCOMPARE(host.enterAnswer(invitation[0][0].toString()), TextProblem::InvitationInsteadOfAnswer);
        QCOMPARE(guest.enterInvitation(answer[0][0].toString()), TextProblem::AnswerInsteadOfInvitation);
        QCOMPARE(host.enterAnswer(answer[0][0].toString()), std::nullopt);
        QVERIFY(answered.wait());
        QCOMPARE(answered[0][0].value<Answer>(), exampleAnswer());
        // For one guest only
        QCOMPARE(host.enterAnswer(answer[0][0].toString()), TextProblem::NotExpected);
    }

    void answerHasToFitTheInvitation()
    {
        TextHostExchange host;
        Offer other = exampleOffer();
        other.secret.fill('0');
        host.publish(other, 1h);
        QCOMPARE(host.enterAnswer(writeText(exampleAnswer(), QDateTime::currentDateTimeUtc())),
                 TextProblem::OtherInvitation);
    }

    void invitationExpires()
    {
        const QString answer = writeText(exampleAnswer(), QDateTime::currentDateTimeUtc());
        TextHostExchange host;
        QSignalSpy failed(&host, &HostExchange::failed);
        host.publish(exampleOffer(), 1ms);
        QVERIFY(failed.wait());
        QCOMPARE(failed[0][0].value<PairingProblem>(), PairingProblem::Expired);
        QCOMPARE(host.enterAnswer(answer), TextProblem::Expired);
    }

    // Its clock may be hours ahead. Only the host knows better.
    void guestOnlyGivesAHintAboutExpiredInvitations()
    {
        TextGuestExchange guest;
        QSignalSpy offered(&guest, &GuestExchange::offered);
        QSignalSpy hint(&guest, &TextGuestExchange::invitationSeemsExpired);
        guest.fetch({});
        const QDateTime now = QDateTime::currentDateTimeUtc();
        QCOMPARE(guest.enterInvitation(writeText(exampleOffer(), now.addSecs(60))), std::nullopt);
        QVERIFY(offered.wait());
        QCOMPARE(hint.size(), 0);
        QCOMPARE(guest.enterInvitation(writeText(exampleOffer(), now.addSecs(-7200))), std::nullopt);
        QVERIFY(offered.wait());
        QCOMPARE(hint.size(), 1);
    }

    void guestStaysInItsRoom()
    {
        const QDateTime later = QDateTime::currentDateTimeUtc().addSecs(60);
        Offer other = exampleOffer();
        other.secret.fill('0');
        TextGuestExchange guest;
        QSignalSpy offered(&guest, &GuestExchange::offered);
        guest.fetch({});
        QCOMPARE(guest.enterInvitation(writeText(exampleOffer(), later)), std::nullopt);
        QCOMPARE(guest.enterInvitation(writeText(other, later)), TextProblem::OtherRoom);
        // As after a loss or a restart of the app
        guest.fetch(exampleOffer().secret);
        QCOMPARE(guest.enterInvitation(writeText(other, later)), TextProblem::OtherRoom);
        QTest::qWait(10);
        QCOMPARE(offered.size(), 0);
        QCOMPARE(guest.enterInvitation(writeText(exampleOffer(), later)), std::nullopt);
        QVERIFY(offered.wait());
    }

    void nothingFollowsAfterCancelling()
    {
        const QDateTime later = QDateTime::currentDateTimeUtc().addSecs(60);
        TextHostExchange host;
        QSignalSpy invitation(&host, &TextHostExchange::invitationReady);
        QSignalSpy answered(&host, &HostExchange::answered);
        QSignalSpy failed(&host, &HostExchange::failed);
        host.publish(exampleOffer(), 1ms);
        host.cancel();
        host.publish(exampleOffer(), 1h);
        QCOMPARE(host.enterAnswer(writeText(exampleAnswer(), later)), std::nullopt);
        host.cancel();

        TextGuestExchange guest;
        QSignalSpy offered(&guest, &GuestExchange::offered);
        QCOMPARE(guest.enterInvitation(writeText(exampleOffer(), later)), TextProblem::NotExpected);
        guest.fetch({});
        QCOMPARE(guest.enterInvitation(writeText(exampleOffer(), later)), std::nullopt);
        guest.cancel();

        QTest::qWait(20);
        QCOMPARE(invitation.size() + answered.size() + failed.size() + offered.size(), 0);
    }
};

QTEST_GUILESS_MAIN(TestTextExchange)
#include "tst_text_exchange.moc"
