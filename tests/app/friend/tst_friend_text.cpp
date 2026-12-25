// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/connection_problem_text.h"
#include "friend/direct/stun_setting.h"
#include "friend/live_clock.h"
#include "friend/room_text.h"

#include <QSet>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace std::chrono_literals;

// Everything that room/ and connections/ can report has a complete German sentence that says what to do.
class TestFriendText : public QObject
{
    Q_OBJECT

private slots:
    void everyRoomProblem();
    void everyPairingProblem();
    void everyTextProblem();
    void everyEnd();
    void everyHint();
    void namesStayAsTheyAre();
    void timeControls();
    void clock_data();
    void clock();
    void stunServer();
    void stunServerIsStored();

private:
    // Complete sentences, no placeholder and no code left over
    static bool isSentence(const QString &text)
    {
        return text.size() > 15 && text.front().isUpper() && text.endsWith(u'.') && !text.contains(u'%');
    }
};

void TestFriendText::everyRoomProblem()
{
    using enum room::RoomProblem;
    QSet<QString> texts;
    for (const auto problem : {NotConnected, HostUnreachable, AppOutdated, HostOutdated, WrongSecret, TooManyAttempts, RoomFull,
                               InvalidName, SeatLost, OpenedElsewhere, RefusedByHost, InvalidMessage, ImpossibleGame, RoomClosed}) {
        for (const bool hasGame : {false, true}) {
            const QString text = roomProblemText(problem, hasGame);
            QVERIFY2(isSentence(text), qPrintable(text));
            QVERIFY2(text.count(u'.') >= 2, qPrintable(text)); // what happened, and what to do
            texts << text;
        }
    }
    QCOMPARE(texts.size(), 16); // Two say the same, three have a second form during a game.

    // In a room for a presentation nobody plays.
    const QString presented = roomProblemText(ImpossibleGame, false, true);
    QVERIFY(isSentence(presented));
    QVERIFY(presented.contains(u"Präsentation"));
    QVERIFY(!presented.contains(u"Spielstand"));
    QCOMPARE(roomProblemText(RoomClosed, false, true), roomProblemText(RoomClosed, false));
}

void TestFriendText::everyPairingProblem()
{
    using enum connections::PairingProblem;
    QSet<QString> texts;
    for (const auto problem : {Expired, NoNetwork, NoDirectWay}) {
        QVERIFY(isSentence(pairingProblemText(problem)));
        texts << pairingProblemText(problem);
    }
    QCOMPARE(texts.size(), 3);
}

void TestFriendText::everyTextProblem()
{
    using enum connections::TextProblem;
    for (const auto side : {connections::Side::Host, connections::Side::Guest}) {
        QSet<QString> texts;
        for (const auto problem : {NothingFound, Incomplete, Damaged, OtherVersion, AnswerInsteadOfInvitation, InvitationInsteadOfAnswer,
                                   Expired, OtherInvitation, OtherRoom, NotExpected}) {
            const QString text = textProblemText(problem, side);
            QVERIFY2(isSentence(text), qPrintable(text));
            texts << text;
        }
        QCOMPARE(texts.size(), 10);
    }
}

void TestFriendText::everyEnd()
{
    using enum room::EndReason;
    constexpr auto kWhite = core::Color::White;
    QSet<QString> texts;
    for (const auto reason : {Checkmate, Resignation, Time, Abandoned}) {
        for (const auto loser : {core::Color::White, core::Color::Black}) {
            const auto winner = loser == kWhite ? core::Result::BlackWins : core::Result::WhiteWins;
            for (const auto result : {winner, core::Result::Draw}) {
                if (result == core::Result::Draw && reason != Time && reason != Abandoned)
                    continue;
                const QString text = gameEndText({reason, loser}, result, kWhite, "Ben");
                QVERIFY2(isSentence(text), qPrintable(text));
                texts << text;
            }
            QCOMPARE(gameResultText(winner, kWhite, "Ben"), loser == kWhite ? "Ben hat gewonnen" : "Du hast gewonnen");
        }
    }
    for (const auto reason : {Stalemate, InsufficientMaterial, SeventyFiveMoves, FivefoldRepetition, FiftyMoves, ThreefoldRepetition,
                              DrawAgreement}) {
        const QString text = gameEndText({reason}, core::Result::Draw, kWhite, "Ben");
        QVERIFY2(isSentence(text), qPrintable(text));
        texts << text;
    }
    for (const auto reason : {Abandoned, Aborted})
        texts << gameEndText({reason}, core::Result::Open, kWhite, "Ben");
    QCOMPARE(texts.size(), 21);
    QCOMPARE(gameResultText(core::Result::Draw, kWhite, "Ben"), "Remis");
    QCOMPARE(gameResultText(core::Result::Open, kWhite, "Ben"), "Ohne Ergebnis");
}

void TestFriendText::everyHint()
{
    room::FairPlayReport report;
    QCOMPARE(fairPlayTexts(report, core::Color::White, "Ben"), QStringList());
    report.players[0].answered = 12;
    report.players[1].late = 3; // A slow connection is no hint.
    QCOMPARE(fairPlayTexts(report, core::Color::White, "Ben"), QStringList());
    report.players[0].timesInBackground = 2;
    report.players[0].timeInBackground = 83s;
    report.players[1] = {.missing = 1, .invalidAnswers = 2, .differentGame = 3, .differentClock = 4, .analysisUnlocked = 5};
    const QStringList expected{"Deine App: 2-mal im Hintergrund, zusammen 1:23",
                               "App von Ben: 5-mal war die Analyse nicht gesperrt",
                               "App von Ben: 3-mal andere Züge gemeldet",
                               "App von Ben: 4-mal andere Uhrzeiten gemeldet",
                               "App von Ben: 1-mal keine Antwort trotz Verbindung",
                               "App von Ben: 2-mal eine unpassende Antwort"};
    QCOMPARE(fairPlayTexts(report, core::Color::White, "Ben"), expected);
    // It accuses nobody.
    for (const QString &line : expected) {
        for (const char *word : {"betr", "Betr", "schumm", "Schumm", "verdächtig", "Verdacht"})
            QVERIFY(!line.contains(QString::fromUtf8(word)));
    }
}

void TestFriendText::namesStayAsTheyAre()
{
    room::FairPlayReport report;
    report.players[1].missing = 1;
    QCOMPARE(fairPlayTexts(report, core::Color::White, "%1 %2").constFirst(), "App von %1 %2: 1-mal keine Antwort trotz Verbindung");
    QCOMPARE(gameEndText({room::EndReason::Resignation, core::Color::Black}, core::Result::WhiteWins, core::Color::White, "<b>%1"),
             "<b>%1 hat aufgegeben.");
}

void TestFriendText::timeControls()
{
    QCOMPARE(timeControlText(std::nullopt), "Ohne Uhr");
    QCOMPARE(timeControlText(room::TimeControl{10min}), "10 min");
    QCOMPARE(timeControlText(room::TimeControl{3min, 2s}), "3 min + 2 s");
    QCOMPARE(timeControlText(room::TimeControl{90s, 1s}), "90 s + 1 s");
}

void TestFriendText::clock_data()
{
    QTest::addColumn<int>("ms");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("low");
    QTest::newRow("hours") << 5'400'000 << "1:30:00" << false;
    QTest::newRow("full minutes") << 600'000 << "10:00" << false;
    QTest::newRow("rounded up") << 599'001 << "10:00" << false;
    QTest::newRow("not low yet") << 20'000 << "0:20" << false;
    QTest::newRow("low") << 19'999 << "0:20" << true;
    QTest::newRow("last whole seconds") << 10'000 << "0:10" << true;
    QTest::newRow("tenths") << 9'940 << "0:10,0" << true;
    QTest::newRow("less") << 4'210 << "0:04,3" << true;
    QTest::newRow("almost over") << 1 << "0:00,1" << true;
    QTest::newRow("over") << 0 << "0:00,0" << true;
}

void TestFriendText::clock()
{
    QFETCH(int, ms);
    const LiveClock clock = liveClock(room::milliseconds(ms), true);
    QTEST(clock.text, "text");
    QTEST(clock.low, "low");
    QVERIFY(clock.running);
}

void TestFriendText::stunServer()
{
    const StunSetting setting;
    for (const char *fine : {"", "  ", "stun.example.org", "stun.example.org:3478", "192.0.2.1:19302", " a.b "})
        QVERIFY2(setting.problem(fine).isEmpty(), fine);
    for (const char *wrong : {"stun:stun.example.org", "https://example.org", "example.org:0", "example.org:70000", "a b", "-a", "a:b:c", "ü.de"})
        QVERIFY2(isSentence(setting.problem(QString::fromUtf8(wrong))), wrong);
}

void TestFriendText::stunServerIsStored()
{
    QSettings().clear();
    StunSetting setting;
    QCOMPARE(setting.server(), setting.standard());
    QCOMPARE(StunSetting::stored().stunHost, connections::WebRtcSettings().stunHost);
    setting.setServer("example.org");
    QCOMPARE(StunSetting::stored().stunHost, "example.org");
    QCOMPARE(StunSetting::stored().stunPort, 3478);
    setting.setServer(" example.org:443 ");
    QCOMPARE(setting.server(), "example.org:443");
    QCOMPARE(StunSetting::stored().stunPort, 443);
    setting.setServer("not valid");
    QCOMPARE(setting.server(), "example.org:443");
    setting.setServer("");
    QCOMPARE(setting.server(), "");
    QCOMPARE(StunSetting::stored().stunHost, "");
    setting.reset();
    QCOMPARE(setting.server(), setting.standard());
}

int main(int argc, char **argv)
{
    // Not the settings of the person who runs this
    const QTemporaryDir home;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home.path());
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("SchachAnalyse");
    QCoreApplication::setApplicationName("tst_friend_text");
    TestFriendText test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_friend_text.moc"
