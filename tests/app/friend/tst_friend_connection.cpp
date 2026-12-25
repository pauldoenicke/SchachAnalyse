// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/create_link.h"
#include "friend/direct/connection_problem_text.h"
#include "friend/direct/direct_rooms.h"
#include "friend_window.h"
#include "link_network.h"

#include <QClipboard>
#include <QScopeGuard>

using namespace std::chrono_literals;

// The way that the app really uses: two texts, and a direct connection between the apps.
class TestFriendConnection : public QObject
{
    Q_OBJECT

private slots:
    void init() { QSettings().clear(); }

    void wholeGameWithWebRtc();
    void textsWithRubbishAround();
    void wrongTexts();
    void textsOfOtherRooms();
    void invitationExpires();
    void expiredForTheGuest();
    void noNetwork();
    void noDirectWay();
    void comesBackWithKnownData();
    void comesBackWithNewTexts();
    void comesBackAfterARestart();
    void guestDoesNotJoin();

private:
    using App = std::unique_ptr<FriendWindow>;

    // Real windows over an invented network, but everything between them is real. No alarm of the room is needed.
    RoomWays ways(const connections::PairingLimits &limits = {})
    {
        return directRooms({.createLink = [this](connections::Side) { return network_->createLink(); }, .limits = limits});
    }
    static App open(const DataFolder &folder, const RoomWays &ways)
    {
        App app = FriendWindow::create(folder, ways);
        if (!app->open())
            qFatal("The window does not open");
        // Most tests are about something else than the question before the first room.
        QSettings().setValue(QStringLiteral("friend/keepsGames"), true);
        app->window()->setProperty("view", QStringLiteral("friend"));
        return app;
    }
    static void invite(FriendWindow &anna)
    {
        anna.game()->setName(QStringLiteral("Anna"));
        anna.game()->createRoom(0, 0, FriendGame::White, true);
        QTRY_VERIFY(!anna.game()->outgoing().isEmpty());
    }
    static void begin(FriendWindow &anna, FriendWindow &ben)
    {
        invite(anna);
        ben.game()->setName(QStringLiteral("Ben"));
        ben.game()->enter(anna.game()->outgoing());
        QTRY_VERIFY(!ben.game()->outgoing().isEmpty());
        anna.game()->enter(ben.game()->outgoing());
        QTRY_COMPARE_WITH_TIMEOUT(ben.game()->state(), FriendGame::Invited, 30s);
        ben.game()->join();
        QTRY_COMPARE(anna.game()->state(), FriendGame::Playing);
        QTRY_COMPARE(ben.game()->state(), FriendGame::Playing);
    }
    static void move(FriendWindow &from, FriendWindow &to, const char *origin, const char *target)
    {
        const int moves = to.moves();
        from.clickMove(origin, target);
        QTRY_COMPARE_WITH_TIMEOUT(to.moves(), moves + 1, 10s);
    }

    std::unique_ptr<LinkNetwork> network_ = std::make_unique<LinkNetwork>();
};

void TestFriendConnection::wholeGameWithWebRtc()
{
    const RoomWays rooms = directRooms({.createLink = [](connections::Side side) {
        return connections::createWebRtcLink(side, {.stunHost = {}, .onlyAddress = QStringLiteral("127.0.0.1")});
    }});
    const DataFolder annasFolder;
    const DataFolder bensFolder;
    const App anna = open(annasFolder, rooms);
    const App ben = open(bensFolder, rooms);

    // Everything as the players do it: click, copy, paste.
    anna->game()->setName("Anna");
    anna->press("Weiß");
    anna->press("Raum erstellen");
    QVERIFY(anna->shows("Dein Raum ist offen"));
    QTRY_VERIFY_WITH_TIMEOUT(!anna->game()->outgoing().isEmpty(), 20s);
    QTRY_VERIFY(!anna->game()->validFor().isEmpty());
    anna->press("Einladung kopieren");
    ben->game()->setName("Ben");
    ben->press("Aus Zwischenablage einfügen");
    QCOMPARE(ben->game()->state(), FriendGame::Answering);
    QVERIFY(ben->shows("Einladung angenommen"));
    QTRY_VERIFY_WITH_TIMEOUT(!ben->game()->outgoing().isEmpty(), 20s);
    ben->press("Antwort kopieren");
    anna->press("Aus Zwischenablage einfügen");
    QTRY_COMPARE_WITH_TIMEOUT(ben->game()->state(), FriendGame::Invited, 30s);
    QTRY_COMPARE(anna->game()->state(), FriendGame::Waiting);
    QVERIFY(ben->shows("10 min"));
    ben->press("Beitreten");
    QTRY_COMPARE(ben->game()->state(), FriendGame::Playing);
    QTRY_COMPARE(anna->game()->state(), FriendGame::Playing);

    move(*anna, *ben, "e2", "e4");
    ben->drag("e7", "e5");
    QTRY_COMPARE(anna->moves(), 2);
    anna->touch("f1", "c4");
    QTRY_COMPARE(ben->moves(), 3);
    move(*ben, *anna, "b8", "c6");
    anna->drag("d1", "h5");
    QTRY_COMPARE(ben->moves(), 5);
    ben->touch("g8", "f6");
    QTRY_COMPARE(anna->moves(), 6);
    move(*anna, *ben, "h5", "f7");
    QTRY_COMPARE(anna->game()->state(), FriendGame::Over);
    QVERIFY(anna->shows("Du hast gewonnen"));
    QVERIFY(ben->shows("Anna hat dich mattgesetzt."));
    QTRY_VERIFY(ben->game()->isFairPlayReported());

    ben->press("Revanche");
    QTRY_VERIFY(anna->shows("Revanche annehmen"));
    anna->press("Revanche annehmen");
    QTRY_COMPARE(ben->game()->state(), FriendGame::Playing);
    QTRY_COMPARE(anna->game()->state(), FriendGame::Playing);
    move(*ben, *anna, "d2", "d4");
    move(*anna, *ben, "d7", "d5");
    QVERIFY(ben->analysis()->isLocked() && anna->analysis()->isLocked());

    // Whoever closes the window says so first.
    anna->window()->close();
    QTRY_VERIFY(anna->shows("Aufgeben und schließen"));
    anna->press("Aufgeben und schließen");
    QTRY_COMPARE_WITH_TIMEOUT(ben->game()->state(), FriendGame::Over, 20s);
    QTRY_VERIFY(!anna->window()->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(!ben->game()->isRoomOpen(), 20s);
    QVERIFY(!ben->analysis()->isLocked());
    QCOMPARE(anna->errors() + ben->errors(), QStringList());
}

void TestFriendConnection::textsWithRubbishAround()
{
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    invite(*anna);
    const QString invitation = anna->game()->outgoing();
    QVERIFY(invitation.startsWith("Ich lade dich zu einer Schachpartie ein."));
    // Quoted, broken into lines, with a greeting before and after it
    QString quoted = "Am 24.12. schrieb Anna:\n> " + invitation;
    for (qsizetype i = 60; i < quoted.size(); i += 63)
        quoted.insert(i, "\n> ");
    ben->game()->setName("Ben");
    ben->load(quoted + "\n\nViele Grüße 🙂"); // the field for games
    QCOMPARE(ben->game()->textProblem(), "");
    QCOMPARE(ben->view(), "friend");
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    QGuiApplication::clipboard()->setText("»" + ben->game()->outgoing() + "« bis gleich!\n" + invitation);
    anna->key(Qt::Key_V, Qt::ControlModifier);
    QCOMPARE(anna->game()->textProblem(), "");
    QTRY_COMPARE(ben->game()->state(), FriendGame::Invited);
}

void TestFriendConnection::wrongTexts()
{
    using enum connections::TextProblem;
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    const auto guestText = [](connections::TextProblem problem) { return textProblemText(problem, connections::Side::Guest); };
    const auto hostText = [](connections::TextProblem problem) { return textProblemText(problem, connections::Side::Host); };
    // Without a room
    QGuiApplication::clipboard()->setText("Hallo!");
    ben->press("Aus Zwischenablage einfügen");
    QVERIFY(ben->shows(guestText(NothingFound)));
    QCOMPARE(ben->game()->state(), FriendGame::Lobby);
    QVERIFY(!ben->game()->isRoomOpen());

    invite(*anna);
    const QString invitation = anna->game()->outgoing();
    const auto refused = [](FriendWindow &app, const QString &text, const QString &problem) {
        const FriendGame::State before = app.game()->state();
        app.game()->enter(text);
        QCOMPARE(app.game()->textProblem(), problem);
        QVERIFY(app.shows(problem));
        QCOMPARE(app.game()->state(), before);
    };
    refused(*ben, invitation.chopped(5), guestText(Incomplete));
    QString damaged = invitation;
    damaged[damaged.size() - 20] = damaged[damaged.size() - 20] == u'a' ? u'b' : u'a';
    refused(*ben, damaged, guestText(Damaged));
    refused(*anna, invitation, hostText(InvitationInsteadOfAnswer));
    refused(*anna, "Hallo!", hostText(NothingFound));

    // A useful one takes the message away.
    ben->game()->enter(invitation);
    QCOMPARE(ben->game()->textProblem(), "");
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    const QString answer = ben->game()->outgoing();
    refused(*ben, answer, guestText(AnswerInsteadOfInvitation)); // one's own
    // Anna has made a new invitation in the meantime.
    anna->press("Neue Einladung erstellen");
    QTRY_VERIFY(!anna->game()->outgoing().isEmpty());
    QVERIFY(anna->game()->outgoing() != invitation);
    refused(*anna, answer, hostText(OtherInvitation));
    ben->game()->enter(anna->game()->outgoing());
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty() && ben->game()->outgoing() != answer);
    anna->game()->enter(ben->game()->outgoing());
    QTRY_COMPARE(ben->game()->state(), FriendGame::Invited);
    refused(*ben, invitation, guestText(NotExpected));
    refused(*anna, answer, hostText(NotExpected));
}

void TestFriendConnection::textsOfOtherRooms()
{
    const DataFolder folders[3];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    const App clara = open(folders[2], ways());
    invite(*clara);
    const QString others = clara->game()->outgoing();
    // Before a connection, the player may still choose another room.
    ben->game()->enter(others);
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    begin(*anna, *ben);
    move(*anna, *ben, "e2", "e4");

    // During a game, the seat must not get lost.
    network_->hasWay = false;
    network_->cut();
    QTRY_VERIFY(!ben->game()->isConnected());
    ben->load(others);
    QCOMPARE(ben->game()->textProblem(), textProblemText(connections::TextProblem::OtherRoom, connections::Side::Guest));
    QVERIFY(ben->analysis()->isLocked());
    QCOMPARE(ben->game()->state(), FriendGame::Playing);
    network_->hasWay = true;
    QTRY_VERIFY_WITH_TIMEOUT((network_->connectAll(), ben->game()->isConnected()), 20s);
    move(*ben, *anna, "e7", "e5");
}

void TestFriendConnection::invitationExpires()
{
    const DataFolder folder;
    const App anna = open(folder, ways({.exchange = 300ms}));
    anna->game()->setName("Anna");
    anna->press("Raum erstellen");
    const QString problem = pairingProblemText(connections::PairingProblem::Expired);
    QTRY_COMPARE(anna->game()->problem(), problem);
    QVERIFY(anna->shows(problem));
    QCOMPARE(anna->game()->state(), FriendGame::Inviting);
    QVERIFY(anna->game()->outgoing().isEmpty());
    // One click makes a new one.
    anna->press("Neue Einladung erstellen");
    QCOMPARE(anna->game()->problem(), "");
    QTRY_VERIFY(!anna->game()->outgoing().isEmpty() || !anna->game()->problem().isEmpty());
    anna->press("Raum schließen");
    QCOMPARE(anna->game()->state(), FriendGame::Lobby);
}

// Only the clock of the host counts, the other one gets a hint.
void TestFriendConnection::expiredForTheGuest()
{
    const DataFolder folders[2];
    const App anna = open(folders[0], ways({.exchange = 1ms}));
    const App ben = open(folders[1], ways());
    anna->game()->setName("Anna");
    QString invitation;
    connect(anna->game(), &FriendGame::changed, this, [&] {
        if (const QString text = anna->game()->outgoing(); !text.isEmpty())
            invitation = text;
    });
    anna->game()->createRoom(0, 0, FriendGame::White, true);
    QTRY_VERIFY(!invitation.isEmpty() || !anna->game()->problem().isEmpty());
    while (invitation.isEmpty()) { // The machine was slow.
        anna->game()->renewInvitation();
        QTRY_VERIFY(!invitation.isEmpty() || !anna->game()->problem().isEmpty());
    }
    QTRY_VERIFY(!anna->game()->problem().isEmpty());
    QTest::qSleep(1100); // The text only has whole seconds.
    ben->game()->enter(invitation);
    QCOMPARE(ben->game()->textProblem(), "");
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    QVERIFY(ben->shows("Nach der Uhr dieses Geräts ist die Einladung schon abgelaufen. Klappt es nicht, bitte deinen Freund um eine neue."));
    disconnect(anna->game(), nullptr, this, nullptr);
}

void TestFriendConnection::noNetwork()
{
    network_->hasAddresses = false;
    const auto restore = qScopeGuard([this] { network_->hasAddresses = true; });
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    const QString problem = pairingProblemText(connections::PairingProblem::NoNetwork);
    anna->game()->setName("Anna");
    anna->game()->createRoom(0, 0, FriendGame::White, true);
    QTRY_COMPARE(anna->game()->problem(), problem);
    network_->hasAddresses = true;
    anna->press("Neue Einladung erstellen");
    QTRY_VERIFY(!anna->game()->outgoing().isEmpty());

    network_->hasAddresses = false;
    ben->game()->enter(anna->game()->outgoing());
    QTRY_COMPARE(ben->game()->problem(), problem);
    QTRY_COMPARE(ben->game()->state(), FriendGame::Lobby);
    QVERIFY(ben->shows(problem));
}

void TestFriendConnection::noDirectWay()
{
    network_->hasWay = false;
    const DataFolder folders[2];
    const App anna = open(folders[0], ways({.connecting = 50ms}));
    const App ben = open(folders[1], ways({.exchange = 500ms, .connecting = 50ms}));
    const QString problem = pairingProblemText(connections::PairingProblem::NoDirectWay);
    invite(*anna);
    ben->game()->enter(anna->game()->outgoing());
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty() || !ben->game()->problem().isEmpty());
    if (!ben->game()->outgoing().isEmpty()) {
        anna->game()->enter(ben->game()->outgoing());
        QTRY_COMPARE(anna->game()->problem(), problem);
        QVERIFY(anna->shows(problem));
        QCOMPARE(anna->game()->state(), FriendGame::Inviting);
    }
    QTRY_COMPARE(ben->game()->problem(), problem);
    QTRY_COMPARE(ben->game()->state(), FriendGame::Lobby);
    network_->hasWay = true;
}

// Neither of the players has to do anything.
void TestFriendConnection::comesBackWithKnownData()
{
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    begin(*anna, *ben);
    move(*anna, *ben, "e2", "e4");
    network_->cut();
    QTRY_VERIFY(!ben->game()->isConnected());
    QVERIFY(ben->game()->isPlaying());
    QTRY_VERIFY_WITH_TIMEOUT((network_->connectAll(), ben->game()->isConnected()), 20s);
    QTRY_VERIFY(!anna->game()->isFriendAway());
    move(*ben, *anna, "e7", "e5");
}

// Without them, there is no way until the network works again.
void TestFriendConnection::comesBackWithNewTexts()
{
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    begin(*anna, *ben);
    move(*anna, *ben, "e2", "e4");
    network_->hasWay = false;
    network_->cut();
    QTRY_VERIFY(anna->game()->isFriendAway());
    QTRY_VERIFY(!ben->game()->isConnected());
    QTRY_VERIFY(!anna->game()->outgoing().isEmpty());
    anna->press("Neu verbinden …");
    QVERIFY(anna->shows("Neu verbinden"));
    QVERIFY(anna->shows("Neue Einladung erstellen"));
    // All three steps: pass on, wait, enter
    QCOMPARE(anna->game()->steps().size(), 3);
    anna->press("Einladung kopieren");
    ben->press("Neu verbinden …");
    QVERIFY(ben->shows("Füge sie hier ein."));
    ben->press("Aus Zwischenablage einfügen");
    QCOMPARE(ben->game()->textProblem(), "");
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    ben->press("Antwort kopieren");
    anna->press("Aus Zwischenablage einfügen");
    QCOMPARE(anna->game()->textProblem(), "");
    network_->hasWay = true;
    QTRY_VERIFY_WITH_TIMEOUT((network_->connectAll(), ben->game()->isConnected()), 20s);
    QTRY_VERIFY(!anna->game()->isFriendAway());
    QVERIFY(anna->item("PlayPage") && ben->item("PlayPage"));
    move(*ben, *anna, "e7", "e5");
    QCOMPARE(anna->errors() + ben->errors(), QStringList());
}

void TestFriendConnection::comesBackAfterARestart()
{
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    App ben = open(folders[1], ways());
    begin(*anna, *ben);
    move(*anna, *ben, "e2", "e4");
    ben.reset();
    QTRY_VERIFY(anna->game()->isFriendAway());
    QTRY_VERIFY(!anna->game()->outgoing().isEmpty());
    ben = open(folders[1], ways());
    QVERIFY(ben->analysis()->isLocked());
    QCOMPARE(ben->game()->state(), FriendGame::Returning);
    QCOMPARE(ben->moves(), 1);
    ben->load(anna->game()->outgoing());
    QCOMPARE(ben->game()->textProblem(), "");
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    QVERIFY(ben->shows("Antwort kopieren"));
    anna->game()->enter(ben->game()->outgoing());
    QTRY_COMPARE_WITH_TIMEOUT(ben->game()->state(), FriendGame::Playing, 20s);
    move(*ben, *anna, "e7", "e5");
}

void TestFriendConnection::guestDoesNotJoin()
{
    const DataFolder folders[2];
    const App anna = open(folders[0], ways());
    const App ben = open(folders[1], ways());
    invite(*anna);
    ben->game()->setName("Ben");
    ben->game()->enter(anna->game()->outgoing());
    QTRY_VERIFY(!ben->game()->outgoing().isEmpty());
    anna->game()->enter(ben->game()->outgoing());
    QTRY_COMPARE(ben->game()->state(), FriendGame::Invited);
    ben->press("Nicht beitreten");
    QCOMPARE(ben->game()->state(), FriendGame::Lobby);
    // The room is still open, with another invitation.
    QTRY_COMPARE_WITH_TIMEOUT(anna->game()->state(), FriendGame::Inviting, 20s);
    QTRY_VERIFY(!anna->game()->outgoing().isEmpty());
}

int main(int argc, char **argv)
{
    return runAppTest<TestFriendConnection>(argc, argv);
}
#include "tst_friend_connection.moc"
