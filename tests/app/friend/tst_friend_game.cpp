// SPDX-License-Identifier: GPL-3.0-or-later
#include "dropped.h"
#include "friend_window.h"

#include "friend/friend_game_archive.h"
#include "load/game_saver.h"

#include <QClipboard>
#include <QScopeGuard>
#include <QSignalSpy>

using namespace std::chrono_literals;

// Games between two real windows, from the invitation to the end, with simulated time.
class TestFriendGame : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QSettings().clear();
        friends_ = std::make_unique<TwoFriends>();
    }
    void cleanup()
    {
        const QStringList errors = friends_->errors();
        friends_.reset();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    }

    void wholeGameThroughTheWindows();
    void clickDragAndTouch();
    void promotion();
    void nobodyMovesForTheOther();
    void pagingChangesNothing();
    void clocks();
    void timeRunsOut();
    void drawOffers();
    void claimedDraw();
    void resigning();
    void rematch();
    void friendIsAway();
    void friendStaysAway();
    void interruption();
    void hostIsGoneForGood();
    void leavingAnInterruptedGame();
    void resigningWhileInterrupted();
    void resigningIsSentUntilItArrives();
    void resigningSurvivesARestart_data();
    void resigningSurvivesARestart();
    void invitationWaitsForTheLastGame();
    void endWithoutMoves();
    void codeInsteadOfTexts();
    void fullRoomIsTriedAgain();
    void roomStaysFull();
    void guestLeavesAndComesBackAfterTheGame();
    void hostClosesTheRoom();
    void unsavedMovesComeBack();
    void otherGameEndsTheView();
    void invitationIsRecognized_data();
    void invitationIsRecognized();
    void closingAsks_data();
    void closingAsks();
    void closingWithoutAGameDoesNotAsk();
    void nickname();
    void otherRoomThanBefore();
    void backNeverLeavesAGameByItself_data();
    void backNeverLeavesAGameByItself();
    void wakesUpAfterTheBackground();

private:
    FriendWindow &anna() { return *friends_->anna; }
    FriendWindow &ben() { return *friends_->ben; }
    void pass(room::milliseconds duration = {}) { friends_->pass(duration); }

    std::unique_ptr<TwoFriends> friends_;
};

void TestFriendGame::wholeGameThroughTheWindows()
{
    // Anna creates a room.
    anna().key(Qt::Key_R, Qt::ControlModifier);
    QCOMPARE(anna().view(), "friend");
    QQuickItem *name = anna().item("AppTextField");
    QVERIFY(name);
    anna().click(name);
    for (const char letter : {'a', 'n', 'n', 'a'})
        QTest::keyClick(anna().window(), letter);
    QCOMPARE(anna().game()->name(), "anna");
    anna().press("5 min + 3 s");
    anna().press("Weiß");
    anna().press("Raum erstellen");
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Inviting);
    QVERIFY(anna().shows("Dein Raum ist offen"));
    anna().press("Code kopieren");
    QVERIFY(anna().shows("Kopiert"));
    QCOMPARE(QGuiApplication::clipboard()->text(), anna().game()->outgoing());

    // Ben pastes the invitation, sees what kind of room it is and joins.
    ben().game()->setName("Ben");
    ben().window()->setProperty("view", "friend");
    ben().press("Aus Zwischenablage einfügen");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    QVERIFY(ben().shows("Raum gefunden"));
    QVERIFY(ben().shows("5 min + 3 s"));
    QCOMPARE(anna().game()->state(), FriendGame::Waiting);
    QVERIFY(anna().shows("Ihr seid verbunden"));
    QVERIFY(!ben().analysis()->isLocked());
    ben().press("Beitreten");
    pass();

    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(app->game()->state(), FriendGame::Playing);
        QCOMPARE(app->view(), "friend");
        QVERIFY(app->analysis()->isLocked());
        QVERIFY(app->item("PlayPage"));
        QVERIFY(app->item("MoveList"));
    }
    QCOMPARE(anna().item("Board")->property("flipped").toBool(), false);
    QCOMPARE(ben().item("Board")->property("flipped").toBool(), true);
    QVERIFY(anna().shows("Du bist am Zug"));
    QVERIFY(ben().shows("anna ist am Zug"));

    // Légal, Paris 1750
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"f1", "c4"}, {"d7", "d6"}, {"g1", "f3"}, {"c8", "g4"}, {"b1", "c3"},
                    {"g7", "g6"}, {"f3", "e5"}, {"g4", "d1"}, {"c4", "f7"}, {"e8", "e7"}, {"c3", "d5"}});
    QCOMPARE(anna().board(), ben().board());
    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(app->game()->state(), FriendGame::Over);
        QVERIFY(!app->analysis()->isLocked());
        QVERIFY(app->shows("Partie analysieren"));
        QVERIFY(app->game()->isFairPlayReported());
        QCOMPARE(app->game()->fairPlayHints(), QStringList());
        QVERIFY(app->shows("Alles stimmte überein: Züge, Uhren und die Sperre der Analyse. Beide Apps waren die ganze Zeit im Vordergrund."));
    }
    QVERIFY(anna().shows("Du hast gewonnen"));
    QVERIFY(anna().shows("Du hast Ben mattgesetzt."));
    QVERIFY(ben().shows("anna hat gewonnen"));
    QVERIFY(ben().shows("anna hat dich mattgesetzt."));

    // Afterwards it is a game like any other.
    ben().press("Partie analysieren");
    QCOMPARE(ben().view(), "analysis");
    QVERIFY(!ben().session()->isLive());
    QVERIFY(ben().analysis()->isRated());
    QCOMPARE(ben().coach()->state(), Coach::NotEvaluated);
    QCOMPARE(ben().item("Board")->property("flipped").toBool(), true);
    const auto &game = ben().session()->game();
    QCOMPARE(game.result(), core::Result::WhiteWins);
    QCOMPARE(QString::fromUtf8(game.header("White")), "anna");
    QCOMPARE(QString::fromUtf8(game.header("Date")), QDate::currentDate().toString("yyyy.MM.dd"));
    const QTemporaryDir folder;
    const QUrl file = QUrl::fromLocalFile(folder.filePath("a.pgn"));
    QCOMPARE(ben().singleton<GameSaver>("GameSaver")->save(file), "");
    ben().startOver();
    ben().loadFile(file);
    QCOMPARE(ben().moves(), 13);
    QCOMPARE(ben().session()->game().result(), core::Result::WhiteWins);
}

void TestFriendGame::clickDragAndTouch()
{
    friends_->begin();
    anna().clickMove("e2", "e4");
    QCOMPARE(anna().moves(), 1); // at once
    pass();
    ben().drag("e7", "e5");
    pass();
    anna().touch("g1", "f3");
    pass();
    ben().touch("b8", "c6");
    pass();
    anna().drag("f1", "c4");
    pass();
    ben().clickMove("f8", "c5");
    pass();
    anna().touch("e1", "g1");
    pass();
    // With the keyboard, which begins in the middle of the second row
    ben().item("Board")->forceActiveFocus();
    QCOMPARE(ben().moves(), 7);
    for (const Qt::Key key : {Qt::Key_Return, Qt::Key_Up, Qt::Key_Return})
        ben().key(key);
    pass();
    QCOMPARE(anna().moves(), 8);
    QCOMPARE(anna().board(), ben().board());
}

void TestFriendGame::promotion()
{
    friends_->begin();
    friends_->play({{"h2", "h4"}, {"g7", "g5"}, {"h4", "g5"}, {"h7", "h6"}, {"g5", "h6"}, {"a7", "a6"}, {"h6", "h7"}, {"a6", "a5"}});
    anna().clickMove("h7", "g8");
    QVERIFY(anna().session()->promotionSquare() >= 0);
    pass();
    QCOMPARE(ben().moves(), 8);
    QTRY_VERIFY(anna().itemWithText("Springer"));
    anna().click(anna().itemWithText("Springer"));
    pass();
    QCOMPARE(anna().session()->promotionSquare(), -1);
    QCOMPARE(ben().moves(), 9);
    QVERIFY(ben().board().startsWith("rnbqkbNr"));
    QCOMPARE(anna().board(), ben().board());
}

void TestFriendGame::nobodyMovesForTheOther()
{
    friends_->begin();
    ben().clickMove("e7", "e5"); // It is not his turn.
    ben().clickMove("e2", "e4");
    ben().drag("d2", "d4");
    QCOMPARE(ben().session()->board()->selected(), -1);
    anna().clickMove("e7", "e5");
    anna().clickMove("e2", "e5"); // not legal
    pass();
    QCOMPARE(anna().moves(), 0);
    QCOMPARE(ben().moves(), 0);
    // Lines cannot be tried out either.
    ben().session()->exploreLine({"e2e4"});
    QCOMPARE(ben().moves(), 0);
    QCOMPARE(ben().session()->game().node(0).children.size(), 0);
}

void TestFriendGame::pagingChangesNothing()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    ben().key(Qt::Key_Home);
    QCOMPARE(ben().session()->currentNode(), 0);
    QCOMPARE(ben().view(), "friend");
    // Old positions cannot be changed.
    ben().clickMove("e2", "e4");
    ben().clickMove("e7", "e5");
    ben().key(Qt::Key_Right);
    ben().clickMove("e7", "e6");
    pass();
    QCOMPARE(ben().moves(), 3);
    QCOMPARE(ben().session()->currentNode(), 1);

    // The opponent goes on, and the own position stays until one step leads back.
    anna().key(Qt::Key_Left);
    ben().press("Zurück zur aktuellen Stellung");
    QCOMPARE(ben().session()->currentNode(), 3);
    ben().clickMove("b8", "c6");
    pass();
    QCOMPARE(anna().session()->currentNode(), 2);
    QCOMPARE(anna().moves(), 4);
    QVERIFY(anna().shows("Du bist am Zug"));
    anna().key(Qt::Key_End);
    QCOMPARE(anna().session()->currentNode(), 4);
    QVERIFY(!anna().shows("Zurück zur aktuellen Stellung"));
    anna().clickMove("f1", "b5");
    pass();
    QCOMPARE(ben().moves(), 5);
}

void TestFriendGame::clocks()
{
    friends_->begin(60, 2);
    const auto text = [](FriendWindow &app, bool white) { return (white ? app.game()->whiteClock() : app.game()->blackClock()).text; };
    pass(10s);
    QTRY_COMPARE(text(anna(), true), "1:00"); // Nobody has moved yet.
    QVERIFY(!anna().game()->whiteClock().running);
    friends_->play({{"e2", "e4"}});
    pass(15s);
    for (FriendWindow *app : {&anna(), &ben()}) {
        QTRY_COMPARE(text(*app, false), "0:45");
        QTRY_COMPARE(text(*app, true), "1:00");
        QTRY_VERIFY(app->game()->blackClock().running);
        QVERIFY(!app->game()->whiteClock().running);
        QVERIFY(!app->game()->blackClock().low);
        QTRY_VERIFY(app->shows("0:45"));
    }
    friends_->play({{"e7", "e5"}});
    QTRY_COMPARE(text(anna(), false), "0:47");
    pass(45s);
    QTRY_COMPARE(text(ben(), true), "0:15");
    QVERIFY(ben().game()->whiteClock().low);
    pass(6500ms);
    QTRY_COMPARE(text(anna(), true), "0:08,5");
    // Whoever pages back still sees the running clocks.
    ben().key(Qt::Key_Home);
    QTRY_VERIFY(ben().shows("0:08,5"));
}

void TestFriendGame::timeRunsOut()
{
    friends_->begin(60);
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    anna().click("d2");
    pass(61s);
    QCOMPARE(anna().game()->state(), FriendGame::Over);
    QVERIFY(anna().shows("Ben hat gewonnen"));
    QVERIFY(anna().shows("Deine Zeit ist abgelaufen."));
    QVERIFY(ben().shows("Du hast gewonnen"));
    QVERIFY(ben().shows("Die Zeit von Anna ist abgelaufen."));
    anna().click("d4");
    QCOMPARE(anna().moves(), 2);
}

void TestFriendGame::drawOffers()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    anna().press("Remis anbieten");
    pass();
    QVERIFY(anna().shows("Du hast Remis angeboten. Ben kann annehmen oder weiterspielen."));
    QVERIFY(ben().shows("Anna bietet dir Remis an."));
    ben().press("Ablehnen");
    pass();
    QVERIFY(anna().shows("Ben hat dein Remisangebot nicht angenommen."));
    QVERIFY(!ben().shows("Anna bietet dir Remis an."));
    // A move declines as well, and the message goes with the next own move.
    anna().key(Qt::Key_D, Qt::ControlModifier);
    pass();
    QVERIFY(!anna().shows("Ben hat dein Remisangebot nicht angenommen."));
    friends_->play({{"e7", "e5"}});
    QVERIFY(anna().shows("Ben hat dein Remisangebot nicht angenommen."));
    friends_->play({{"g1", "f3"}});
    QVERIFY(!anna().shows("Ben hat dein Remisangebot nicht angenommen."));

    ben().press("Remis anbieten");
    pass();
    anna().press("Annehmen");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(ben().shows("Remis"));
    QVERIFY(ben().shows("Ihr habt euch auf Remis geeinigt."));
    QCOMPARE(ben().session()->game().result(), core::Result::Draw);
}

void TestFriendGame::claimedDraw()
{
    friends_->begin();
    for (int i = 0; i < 2; ++i) {
        QVERIFY(!anna().shows("Remis beanspruchen"));
        friends_->play({{"g1", "f3"}, {"g8", "f6"}, {"f3", "g1"}, {"f6", "g8"}});
    }
    QVERIFY(!ben().shows("Remis beanspruchen"));
    anna().press("Remis beanspruchen");
    pass();
    QVERIFY(anna().shows("Remis beansprucht: Dieselbe Stellung stand zum dritten Mal auf dem Brett."));
    QCOMPARE(ben().session()->game().result(), core::Result::Draw);
}

void TestFriendGame::resigning()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().press("Aufgeben …");
    QTRY_VERIFY(ben().shows("Partie aufgeben?"));
    QTRY_VERIFY(ben().itemWithText("Weiterspielen")->hasActiveFocus());
    ben().key(Qt::Key_Escape);
    QTRY_VERIFY(!ben().shows("Partie aufgeben?"));
    ben().press("Aufgeben …");
    QTRY_VERIFY(ben().shows("Weiterspielen"));
    ben().press("Weiterspielen");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);

    QTRY_VERIFY(!ben().shows("Partie aufgeben?"));
    ben().key(Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(ben().shows("Aufgeben"));
    ben().press("Aufgeben");
    pass();
    QVERIFY(ben().shows("Du hast aufgegeben."));
    QVERIFY(anna().shows("Ben hat aufgegeben."));

    // A question about a game that is over disappears.
    friends_->anna->game()->agreeToRematch();
    friends_->ben->game()->agreeToRematch();
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QTRY_VERIFY(!ben().shows("Partie aufgeben?"));
    ben().key(Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(ben().shows("Partie aufgeben?"));
    QVERIFY(ben().shows("Ihr habt noch nicht beide gezogen, deshalb endet die Partie ohne Ergebnis."));
    anna().game()->resign();
    pass();
    QTRY_VERIFY(!ben().shows("Partie aufgeben?"));
    // Before both have moved, nobody loses.
    QVERIFY(ben().shows("Ohne Ergebnis"));
    QVERIFY(ben().shows("Die Partie endete, bevor beide gezogen haben. Sie zählt nicht."));
    QVERIFY(!ben().shows("Partie analysieren"));
}

void TestFriendGame::rematch()
{
    friends_->begin(300);
    friends_->play({{"f2", "f3"}, {"e7", "e5"}, {"g2", "g4"}, {"d8", "h4"}});
    QCOMPARE(anna().game()->state(), FriendGame::Over);
    // Anna already looks at the game.
    anna().press("Partie analysieren");
    QCOMPARE(anna().view(), "analysis");
    ben().press("Revanche");
    pass();
    QVERIFY(ben().itemWithText("Raum verlassen"));
    QVERIFY(ben().game()->wantsRematch());
    QCOMPARE(anna().view(), "analysis");
    anna().window()->setProperty("view", "friend");
    QVERIFY(anna().shows("Ben möchte eine Revanche."));
    anna().window()->setProperty("view", "analysis");
    anna().game()->agreeToRematch();
    pass();
    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(app->game()->state(), FriendGame::Playing);
        QCOMPARE(app->view(), "friend");
        QVERIFY(app->analysis()->isLocked());
        QCOMPARE(app->moves(), 0);
        QTRY_COMPARE(app->game()->whiteClock().text, "5:00");
    }
    QCOMPARE(anna().item("Board")->property("flipped").toBool(), true);
    QCOMPARE(ben().item("Board")->property("flipped").toBool(), false);
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    QVERIFY(ben().shows("Du bist am Zug"));
}

void TestFriendGame::friendIsAway()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    QVERIFY(anna().game()->isFriendAway());
    QTRY_VERIFY(anna().shows("Ben ist nicht erreichbar. Die Partie wartet noch 4:59."));
    QVERIFY(anna().analysis()->isLocked());
    // The game goes on meanwhile.
    anna().clickMove("g1", "f3");
    QCOMPARE(anna().moves(), 3);
    pass(100s);
    QTRY_VERIFY(anna().shows("Ben ist nicht erreichbar. Die Partie wartet noch 3:19."));
    anna().press("Neu verbinden …");
    QVERIFY(anna().shows("Neu verbinden"));
    QVERIFY(anna().game()->outgoing() == friends_->rooms.newestCode());
    anna().key(Qt::Key_Escape);
    QVERIFY(anna().item("PlayPage"));
    QCOMPARE(anna().view(), "friend");
    anna().press("Neu verbinden …");

    friends_->rooms.reachable = true;
    pass(10s);
    QVERIFY(!anna().game()->isFriendAway());
    QVERIFY(anna().item("PlayPage")); // The page has done its work.
    QCOMPARE(ben().moves(), 3);
    friends_->play({{"b8", "c6"}});
}

void TestFriendGame::friendStaysAway()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(299s);
    QCOMPARE(anna().game()->state(), FriendGame::Playing);
    QVERIFY(anna().analysis()->isLocked());
    pass(2s);
    QCOMPARE(anna().game()->state(), FriendGame::Over);
    QVERIFY(anna().shows("Du hast gewonnen"));
    QVERIFY(anna().shows("Ben war über fünf Minuten lang nicht erreichbar."));
    QVERIFY(!anna().analysis()->isLocked());
}

void TestFriendGame::interruption()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass();
    QVERIFY(ben().analysis()->isLocked());
    QTRY_VERIFY(ben().shows("Die Verbindung ist unterbrochen. Dein Platz bleibt noch 5:00 frei."));
    // Moves are kept for later, everything else has to wait.
    ben().clickMove("e7", "e5");
    QCOMPARE(ben().moves(), 2);
    QVERIFY(!ben().shows("Remis anbieten")); // disabled
    pass(30s);
    QTRY_VERIFY(ben().shows("Die Verbindung ist unterbrochen. Dein Platz bleibt noch 4:30 frei."));
    QCOMPARE(anna().moves(), 1);
    friends_->rooms.reachable = true;
    pass(10s);
    QVERIFY(ben().game()->isConnected());
    QCOMPARE(anna().moves(), 2);
    friends_->play({{"g1", "f3"}, {"b8", "c6"}});
}

// Without a result, but the game is over, so analysis and coach are there.
void TestFriendGame::hostIsGoneForGood()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(5min + 10s);
    QVERIFY(ben().analysis()->isLocked());
    pass(40s); // It gives up when an attempt fails after that.
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(!ben().analysis()->isLocked());
    QVERIFY(ben().shows("Ohne Ergebnis"));
    QVERIFY(ben().shows("Dein Freund war über fünf Minuten lang nicht erreichbar, deshalb ist die Partie ohne Ergebnis zu Ende. Verabredet euch für eine neue."));
    QVERIFY(!ben().game()->isRoomOpen());
    ben().press("Partie analysieren");
    QCOMPARE(ben().view(), "analysis");
    QVERIFY(ben().analysis()->isRated());
    QCOMPARE(ben().coach()->state(), Coach::NotEvaluated);
    QCOMPARE(ben().session()->game().result(), core::Result::Open);

    // A file remembers that it was over.
    ben().singleton<GameSaver>("GameSaver")->copy();
    ben().startOver();
    ben().load(QGuiApplication::clipboard()->text());
    QVERIFY(ben().analysis()->isRated());
}

void TestFriendGame::leavingAnInterruptedGame()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    ben().press("Neu verbinden …");
    ben().press("Partie verlassen …");
    QTRY_VERIFY(ben().shows("Partie verlassen?"));
    QVERIFY(ben().analysis()->isLocked());
    ben().press("Partie verlassen");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(ben().shows("Du hast die Partie verlassen. Für Anna zählt sie als aufgegeben."));
    QVERIFY(!ben().analysis()->isLocked());
    QTRY_VERIFY(!ben().shows("Weiterspielen"));
    ben().press("Partie analysieren");
    QVERIFY(ben().analysis()->isRated());
    // There is no way back.
    friends_->rooms.reachable = true;
    pass(30s);
    QVERIFY(anna().game()->isFriendAway());
    QCOMPARE(ben().moves(), 2);
}

// The question was open when the connection broke. Resigning counts, and the friend gets to know it later.
void TestFriendGame::resigningWhileInterrupted()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    ben().press("Aufgeben …");
    QTRY_VERIFY(ben().shows("Partie aufgeben?"));
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    ben().press("Aufgeben");
    QTRY_VERIFY(ben().shows("Du hast aufgegeben. Anna erfährt es, sobald die Verbindung wieder da ist, spätestens in 4:59 endet die Partie."));
    QVERIFY(ben().game()->isResigning());
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().analysis()->isLocked()); // It is not over yet.
    ben().clickMove("b8", "c6"); // but no more moves
    QCOMPARE(ben().moves(), 3);
    pass(20s);
    friends_->rooms.reachable = true;
    pass(10s);
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QCOMPARE(anna().game()->state(), FriendGame::Over);
    QVERIFY(anna().shows("Ben hat aufgegeben."));
    QVERIFY(!ben().analysis()->isLocked());
    // It does not count for the next game.
    anna().game()->agreeToRematch();
    ben().game()->agreeToRematch();
    pass(1s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(!ben().game()->isResigning());
}

// The first connection breaks again before the host has heard of it.
void TestFriendGame::resigningIsSentUntilItArrives()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    ben().game()->resign();
    friends_->rooms.reachable = true;
    // As soon as it was sent, the connection is gone. What was on its way gets lost.
    bool wasCut = false;
    connect(ben().game(), &FriendGame::changed, this, [&] {
        if (ben().game()->isConnected() && !std::exchange(wasCut, true))
            friends_->rooms.cut();
    });
    QVERIFY(AppWindow::waitUntil([&] { friends_->rooms.time.advance(100ms); return wasCut && !ben().game()->isConnected(); }));
    QCOMPARE(anna().game()->state(), FriendGame::Playing);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().game()->isResigning());
    pass(20s);
    QCOMPARE(anna().game()->state(), FriendGame::Over);
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(anna().shows("Ben hat aufgegeben."));
}

void TestFriendGame::resigningSurvivesARestart_data()
{
    QTest::addColumn<bool>("resigns");
    QTest::newRow("resigned") << true;
    QTest::newRow("file of an older version") << false;
}

void TestFriendGame::resigningSurvivesARestart()
{
    QFETCH(bool, resigns);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    if (resigns)
        ben().game()->resign();
    friends_->ben.reset();
    pass(1s);
    if (!resigns) {
        QFile seat(friends_->bensFolder.seatFile());
        QVERIFY(seat.open(QIODevice::ReadOnly));
        const QByteArray content = seat.readAll();
        seat.close();
        QByteArray older = content;
        older.replace("\"resigns\":false,", "");
        QVERIFY(older != content);
        QVERIFY(seat.open(QIODevice::WriteOnly));
        seat.write(older);
        seat.close();
    }
    friends_->ben = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways());
    QVERIFY(ben().open());
    QCOMPARE(ben().game()->state(), FriendGame::Returning);
    QCOMPARE(ben().game()->isResigning(), resigns);
    QCOMPARE(ben().shows("Du hast aufgegeben. Anna erfährt es, sobald die Verbindung wieder da ist."), resigns);
    friends_->rooms.reachable = true;
    ben().game()->enter(friends_->rooms.newestCode());
    pass(10s);
    QCOMPARE(ben().game()->state(), resigns ? FriendGame::Over : FriendGame::Playing);
    QCOMPARE(anna().game()->state(), resigns ? FriendGame::Over : FriendGame::Playing);
}

// Only the question before leaving the room can decide about it.
void TestFriendGame::invitationWaitsForTheLastGame()
{
    ben().load("1. d4 d5 *");
    ben().session()->goToEnd();
    ben().drag("c2", "c4");
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    anna().game()->leave();
    QTRY_VERIFY(!anna().game()->isClosing());
    pass();
    friends_->createRoom();
    ben().game()->enter(anna().game()->outgoing());
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QCOMPARE(ben().game()->textProblem(), "Deine letzte Partie ist noch nicht gespeichert. Speichere sie oder verlasse zuerst den Raum, dann kannst du die Einladung annehmen.");
    ben().press("Neue Partie mit einem Freund");
    QTRY_VERIFY(ben().shows("Verwerfen"));
    ben().press("Verwerfen");
    QTRY_COMPARE(ben().game()->state(), FriendGame::Lobby);
    ben().game()->enter(anna().game()->outgoing());
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
}

// The board is an ordinary one again.
void TestFriendGame::endWithoutMoves()
{
    friends_->begin();
    ben().game()->resign();
    pass();
    ben().press("Analyse");
    QCOMPARE(ben().view(), "analysis");
    QVERIFY(!ben().session()->isLive());
    ben().clickMove("e2", "e4");
    ben().clickMove("e7", "e5");
    QCOMPARE(ben().session()->currentNode(), 2);
}

// Another way into a room fits the same pages: a code to enter, nothing to send back, and nothing to set.
void TestFriendGame::codeInsteadOfTexts()
{
    const auto fields = [](FriendWindow &app) {
        app.window()->grabWindow();
        return app.item("FriendText");
    };
    anna().game()->setName("Anna");
    anna().window()->setProperty("view", "friend");
    anna().press("Weiß");
    anna().press("Raum erstellen");
    pass();
    QVERIFY(anna().shows("Nenne deinem Freund diesen Code."));
    QVERIFY(anna().shows(friends_->rooms.newestCode()));
    QVERIFY(!fields(anna())); // No answer is asked for.
    QVERIFY(!anna().shows("Neue Einladung erstellen")); // There is only this code.
    QCOMPARE(anna().game()->copyAction(), "Code kopieren");

    ben().game()->setName("Ben");
    ben().window()->setProperty("view", "friend");
    QQuickItem *field = fields(ben());
    QVERIFY(field && field->property("label").toString() == "Code deines Freundes");
    ben().activate();
    for (QQuickItem *item = field; item; ) {
        QQuickItem *next = nullptr;
        for (QQuickItem *child : item->childItems()) {
            if (child->inherits("QQuickTextArea"))
                child->forceActiveFocus();
            else if (child->inherits("QQuickScrollView") || child->inherits("QQuickFlickable") || item->inherits("QQuickFlickable"))
                next = child;
        }
        item = next;
    }
    for (const QChar letter : friends_->rooms.newestCode())
        QTest::keyClick(ben().window(), letter.toLatin1());
    ben().press("Weiter");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    ben().press("Beitreten");
    pass();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});

    // Coming back works in its own way as well.
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    ben().press("Neu verbinden …");
    QVERIFY(ben().shows("Gib den Code noch einmal ein."));
    friends_->rooms.reachable = true;
    pass(10s);
    friends_->play({{"g1", "f3"}});

    ben().game()->resign();
    pass();
    ben().window()->setProperty("view", "friendSettings");
    ben().window()->grabWindow();
    QVERIFY(ben().shows("Partien automatisch sichern"));
    QVERIFY(!ben().item("DirectSettings"));
    QVERIFY(!ben().shows("STUN-Server"));
}

// The room has not noticed yet that the connection of the last guest is gone, as after a restart of his app.
void TestFriendGame::fullRoomIsTriedAgain()
{
    friends_->begin();
    anna().game()->resign();
    pass();
    friends_->rooms.guestLine->freeze();
    const auto again = FriendWindow::create(DataFolder(), friends_->rooms.ways());
    QVERIFY(again->open());
    again->game()->setName("Ben");
    again->game()->enter(friends_->rooms.newestCode());
    pass();
    QCOMPARE(again->game()->state(), FriendGame::Invited);
    again->game()->join();
    pass();
    QCOMPARE(again->game()->state(), FriendGame::Waiting);
    QVERIFY(again->shows("Einen Moment noch"));
    pass(8s);
    QVERIFY(again->game()->isRetrying());
    pass(10s);
    QVERIFY(!again->game()->isRetrying());
    QCOMPARE(again->game()->state(), FriendGame::Waiting);
    again->press("Partie beginnen");
    pass();
    anna().press("Revanche annehmen");
    pass();
    QCOMPARE(again->game()->state(), FriendGame::Playing);
    QCOMPARE(again->errors(), QStringList());
}

void TestFriendGame::roomStaysFull()
{
    friends_->begin();
    const auto clara = FriendWindow::create(DataFolder(), friends_->rooms.ways());
    QVERIFY(clara->open());
    clara->game()->setName("Clara");
    clara->game()->enter(friends_->rooms.newestCode());
    pass();
    clara->game()->join();
    pass(16s);
    QCOMPARE(clara->game()->state(), FriendGame::Waiting);
    pass(6s);
    QCOMPARE(clara->game()->state(), FriendGame::Lobby);
    QVERIFY(clara->shows("In diesem Raum sind schon zwei Spieler. Bitte deinen Freund, einen neuen Raum zu erstellen."));
    QCOMPARE(anna().game()->state(), FriendGame::Playing);
    QVERIFY(!clara->analysis()->isLocked());
    QCOMPARE(clara->errors(), QStringList());
}

void TestFriendGame::guestLeavesAndComesBackAfterTheGame()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    anna().game()->resign();
    pass();
    ben().press("Raum verlassen");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
    QCOMPARE(ben().moves(), 2); // The game stays on the board.
    QVERIFY(anna().shows("Ben ist gerade nicht im Raum."));
    QVERIFY(!anna().shows("Revanche"));
    QTRY_VERIFY(!ben().game()->isClosing());
    pass();
    anna().press("Neu einladen …");
    QVERIFY(anna().shows("Code kopieren"));
    ben().game()->enter(anna().game()->outgoing());
    pass();
    ben().game()->join();
    pass();
    QVERIFY(anna().game()->isFriendPresent());
    QVERIFY(anna().shows("Revanche"));
    anna().game()->agreeToRematch();
    ben().game()->agreeToRematch();
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
}

void TestFriendGame::hostClosesTheRoom()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    anna().press("Raum schließen");
    QCOMPARE(anna().game()->state(), FriendGame::Lobby);
    QTRY_VERIFY(!anna().game()->isClosing());
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(ben().shows("Du hast aufgegeben."));
    QVERIFY(ben().shows("Dein Freund hat den Raum geschlossen. Für eine weitere Partie braucht ihr einen neuen Raum."));
    QVERIFY(!ben().shows("Revanche"));
    ben().press("Neue Partie mit einem Freund");
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
}

void TestFriendGame::unsavedMovesComeBack()
{
    ben().load("1. d4 d5 *");
    ben().session()->goToEnd();
    ben().drag("c2", "c4");
    QVERIFY(ben().session()->isModified());
    friends_->begin();
    QVERIFY(!ben().session()->isModified());
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    anna().game()->resign();
    pass();
    // The question about them comes before the finished game takes their place.
    ben().press("Partie analysieren");
    QTRY_VERIFY(ben().shows("Eigene Züge speichern?"));
    QCOMPARE(ben().session()->currentNode(), 3);
    ben().press("Abbrechen");
    QTRY_VERIFY(!ben().shows("Eigene Züge speichern?"));
    // Back to the finished game, so that neither of the two gets lost
    QCOMPARE(ben().view(), "friend");
    QCOMPARE(ben().session()->game().result(), core::Result::BlackWins);
    QVERIFY(ben().session()->coversMoves());
    ben().press("Partie analysieren");
    QTRY_VERIFY(ben().shows("Verwerfen"));
    ben().press("Verwerfen");
    QTRY_COMPARE(ben().session()->game().result(), core::Result::BlackWins);
    QVERIFY(ben().session()->isOnlyHere()); // Nobody has saved it yet.
}

void TestFriendGame::otherGameEndsTheView()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    anna().game()->resign();
    pass();
    QVERIFY(ben().session()->isLive());
    ben().load("1. d4 d5 2. c4 *");
    QTRY_VERIFY(ben().shows("Partie speichern?"));
    ben().press("Verwerfen");
    QVERIFY(!ben().session()->isLive());
    QCOMPARE(ben().moves(), 3);
    QCOMPARE(ben().view(), "analysis");
    // The finished one can still be opened.
    ben().window()->setProperty("view", "friend");
    ben().press("Partie analysieren");
    QCOMPARE(ben().moves(), 2);
}

void TestFriendGame::invitationIsRecognized_data()
{
    using Way = std::function<void(FriendWindow &, const QString &)>;
    QTest::addColumn<Way>("give");
    QTest::newRow("shortcut for pasting") << Way([](FriendWindow &app, const QString &text) {
        QGuiApplication::clipboard()->setText(text);
        app.key(Qt::Key_V, Qt::ControlModifier);
    });
    QTest::newRow("dropped") << Way([](FriendWindow &app, const QString &text) {
        Dropped dropped(app.window(), {}, text);
        QVERIFY(dropped.enter());
        dropped.drop();
    });
    QTest::newRow("field for games") << Way([](FriendWindow &app, const QString &text) { app.loader()->loadText(text); });
}

void TestFriendGame::invitationIsRecognized()
{
    using Way = std::function<void(FriendWindow &, const QString &)>;
    QFETCH(Way, give);
    friends_->createRoom();
    ben().game()->setName("Ben");
    give(ben(), "Hallo Ben!\n> " + anna().game()->outgoing());
    pass();
    QCOMPARE(ben().view(), "friend");
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    ben().game()->join();
    pass();
    friends_->play({{"e2", "e4"}});

    // The friend comes back with another invitation, although nothing else can be loaded.
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    give(ben(), anna().game()->outgoing());
    QCOMPARE(ben().game()->textProblem(), "");
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().analysis()->isLocked());
}

void TestFriendGame::closingAsks_data()
{
    QTest::addColumn<bool>("host");
    QTest::newRow("host") << true;
    QTest::newRow("guest") << false;
}

void TestFriendGame::closingAsks()
{
    QFETCH(bool, host);
    friends_->begin();
    // As long as not both have moved, nobody gives up anything.
    {
        FriendWindow &app = host ? anna() : ben();
        app.window()->close();
        QTRY_VERIFY(app.shows("Während der Partie schließen?"));
        QVERIFY(app.shows(host ? "Ihr habt noch nicht beide gezogen, deshalb endet die Partie gegen Ben ohne Ergebnis. Dein Raum wird geschlossen."
                               : "Ihr habt noch nicht beide gezogen, deshalb endet die Partie gegen Anna ohne Ergebnis. Du verlässt den Raum."));
        QVERIFY(FriendWindow::findButton(app.window()->contentItem(), "Weiterspielen"));
        QVERIFY(app.shows("Partie beenden und schließen"));
        app.press("Weiterspielen");
        QTRY_VERIFY(!app.shows("Während der Partie schließen?"));
    }
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    FriendWindow &closing = host ? anna() : ben();
    FriendWindow &other = host ? ben() : anna();
    closing.window()->close();
    QVERIFY(closing.window()->isVisible());
    QTRY_VERIFY(closing.shows("Während der Partie schließen?"));
    QVERIFY(closing.shows(host ? "Du gibst die Partie gegen Ben damit auf, und dein Raum wird geschlossen."
                               : "Du gibst die Partie gegen Anna damit auf und verlässt den Raum."));
    closing.press("Weiterspielen");
    QTRY_VERIFY(!closing.shows("Während der Partie schließen?"));
    friends_->play({{"g1", "f3"}});

    closing.key(Qt::Key_Q, Qt::ControlModifier);
    QTRY_VERIFY(closing.shows("Aufgeben und schließen"));
    closing.press("Aufgeben und schließen");
    QTRY_VERIFY(closing.shows("Verwerfen")); // It is not saved.
    closing.press("Verwerfen");
    pass();
    QTRY_VERIFY(!closing.window()->isVisible());
    pass();
    QCOMPARE(other.game()->state(), FriendGame::Over);
    QVERIFY(other.shows("Du hast gewonnen"));
    QVERIFY(!closing.game()->isPlaying());
    QVERIFY(!QFile::exists((host ? friends_->annasFolder : friends_->bensFolder).seatFile()));
}

void TestFriendGame::closingWithoutAGameDoesNotAsk()
{
    friends_->createRoom();
    anna().window()->close();
    QTRY_VERIFY(!anna().window()->isVisible());
    QVERIFY(!anna().game()->isRoomOpen());
    ben().window()->close();
    QVERIFY(!ben().window()->isVisible());
}

void TestFriendGame::nickname()
{
    anna().window()->setProperty("view", "friend");
    QVERIFY(!anna().shows("Gib einen Spitznamen ein. Dein Freund sieht ihn neben dem Brett."));
    anna().press("Raum erstellen");
    QCOMPARE(anna().game()->state(), FriendGame::Lobby);
    QVERIFY(anna().shows("Gib einen Spitznamen ein. Dein Freund sieht ihn neben dem Brett."));
    anna().game()->setName(QString(21, 'x'));
    QVERIFY(anna().shows("Der Spitzname darf höchstens 20 Zeichen haben und keine unsichtbaren."));
    anna().press("Raum erstellen");
    QCOMPARE(anna().game()->state(), FriendGame::Lobby);
    anna().game()->setName(" Anna-Lena ");
    QCOMPARE(anna().game()->nameProblem(), "");
    QCOMPARE(QSettings().value("friend/name").toString(), "Anna-Lena");
    const auto again = FriendWindow::create(DataFolder(), friends_->rooms.ways());
    QCOMPARE(again->game()->name(), "Anna-Lena");
}

// The friend has closed the first room and sends an invitation to another one.
void TestFriendGame::otherRoomThanBefore()
{
    friends_->createRoom();
    const QString first = anna().game()->outgoing();
    friends_->rooms.reachable = false;
    ben().game()->setName("Ben");
    ben().game()->enter(first);
    anna().game()->leave();
    QTRY_VERIFY(!anna().game()->isClosing());
    friends_->rooms.reachable = true;
    friends_->createRoom();
    QVERIFY(anna().game()->outgoing() != first);
    ben().game()->enter(anna().game()->outgoing());
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    ben().game()->join();
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
}

// Rule H6, for the gesture of Android and the swipe on the iPhone
void TestFriendGame::backNeverLeavesAGameByItself_data()
{
    QTest::addColumn<bool>("isGesture");
    QTest::newRow("gesture") << true;
    QTest::newRow("swipe") << false;
}

void TestFriendGame::backNeverLeavesAGameByItself()
{
    QFETCH(bool, isGesture);
    ben().window()->setProperty("phone", true);
    ben().resize({393, 852});
    const auto back = [&] {
        if (isGesture)
            ben().key(Qt::Key_Back);
        else
            QMetaObject::invokeMethod(ben().window(), "goBack");
        QTest::qWait(1);
    };
    const auto layer = [&] { return ben().window()->property("topLayer").toString(); };
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});

    // Whatever lies above the game closes first.
    ben().window()->setProperty("view", "appearance");
    back();
    QCOMPARE(ben().view(), "friend");
    ben().press("Aufgeben …");
    QTRY_VERIFY(ben().shows("Weiterspielen"));
    QCOMPARE(layer(), "friendQuestion");
    back();
    QTRY_VERIFY(!ben().shows("Weiterspielen"));
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass();
    ben().press("Neu verbinden …");
    QCOMPARE(layer(), "reconnecting");
    back();
    QCOMPARE(layer(), "");
    friends_->rooms.reachable = true;
    pass(10s);

    // Now only the game is left. The gesture asks, and asking again answers with no.
    back();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().window()->isVisible());
    if (isGesture) {
        QTRY_VERIFY(ben().shows("Aufgeben und schließen"));
        back();
        QTRY_VERIFY(!ben().shows("Aufgeben und schließen"));
    }
    QVERIFY(!ben().shows("Aufgeben und schließen"));
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    friends_->play({{"g1", "f3"}});
}

// Timers do not run in the background, so the connection has to hear that the app is back.
void TestFriendGame::wakesUpAfterTheBackground()
{
    const auto setState = [](Qt::ApplicationState state) { emit qGuiApp->applicationStateChanged(state); };
    friends_->begin();
    // Both apps are in this process, so everything counts twice.
    setState(Qt::ApplicationInactive); // for example a message of the system, or another window on the desktop
    setState(Qt::ApplicationActive);
    QCOMPARE(friends_->rooms.wakeUps, 0);
    for (const auto background : {Qt::ApplicationSuspended, Qt::ApplicationHidden}) {
        friends_->rooms.wakeUps = friends_->rooms.time.wakeUps = 0;
        setState(Qt::ApplicationInactive);
        setState(background);
        setState(Qt::ApplicationInactive);
        QCOMPARE(friends_->rooms.wakeUps, 0);
        setState(Qt::ApplicationActive);
        QCOMPARE(friends_->rooms.wakeUps, 2);
        QCOMPARE(friends_->rooms.time.wakeUps, 2);
    }
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
}

int main(int argc, char **argv)
{
    return runAppTest<TestFriendGame>(argc, argv);
}
#include "tst_friend_game.moc"
