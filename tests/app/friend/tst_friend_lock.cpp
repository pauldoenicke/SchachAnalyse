// SPDX-License-Identifier: GPL-3.0-or-later
#include "dropped.h"
#include "engine/engine.h"
#include "friend_window.h"

#include "analysis/move_preview.h"
#include "coach/best_move.h"
#include "friend/foreground_watch.h"
#include "game/session_keeper.h"
#include "load/incoming_games.h"
#include "load/recent_games.h"

#include <QClipboard>
#include <QDirIterator>
#include <QMutex>
#include <QThread>
#include <QFile>
#include <QFileOpenEvent>
#include <QQmlContext>
#include <QQmlExpression>
#include <QScopeGuard>

#include <atomic>

#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/resource.h>
#endif

using namespace std::chrono_literals;

namespace {

const auto kPgn = QStringLiteral("1. d4 d5 2. c4 *");
QStringList messages; // everything the app writes to its log

void collect(QtMsgType, const QMessageLogContext &, const QString &text)
{
    messages << text;
}

// Every engine that somebody asks for is a violation of the rule.
struct CountedEngines
{
    EngineProvider provider()
    {
        EngineProvider provider = engineProgram(QStringLiteral(TEST_ENGINE));
        provider.create = [this, create = provider.create](const QString &id) {
            ++count;
            return create(id);
        };
        return provider;
    }
    int count = 0;
};

} // namespace

// Rule T5: during a game against a friend there is no help of any kind, in no window and in no state.
class TestFriendLock : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QSettings().clear();
        engines_ = std::make_unique<CountedEngines>();
        friends_ = std::make_unique<TwoFriends>(engines_->provider());
    }
    void cleanup()
    {
        const QStringList errors = friends_->errors();
        friends_.reset();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    }

    void everyStateIsLocked_data();
    void everyStateIsLocked();
    void runningAnalysisEnds();
    void afterTheGameEverythingIsBack();
    void secondWindowIsLocked();
    void secondWindowCannotTakePart();
    void newWindowDuringAGame();
    void onlyOneWindowHasARoom();
    void guestComesBackAfterARestart();
    void phoneIsClosedDuringAGame_data();
    void phoneIsClosedDuringAGame();
    void phoneIsClosedAfterAGame();
    void sharedInvitationLeadsBack();
    void guestGivesUpAfterARestart();
    void waitingTooLongAfterARestart();
    void hostCannotComeBackAfterARestart();
    void otherWindowTakesOverAfterACrash();
    void windowWithAFinishedGameTakesOver();
    void takingOverKeepsTheFinishedGame();
    void ownMovesBelowAGameOpenedElsewhere();
    void otherFriendAfterTakingOver();
    void invitationDuringALostGame();
    void unwritableFolder_data();
    void unwritableFolder();
    void noGameWithoutAStoredSeat();
    void fullDiskWhenAGameBegins_data();
    void fullDiskWhenAGameBegins();
    void fullDiskDuringAGame();
    void fullDiskAfterARestart_data();
    void fullDiskAfterARestart();
    void presentationNeedsNoSeat();
    void seatGoesBeforeTheMark();
    void damagedSeatLocksNothing_data();
    void damagedSeatLocksNothing();
    void seatIsPrivateAndTemporary();
    void openedElsewhere();
    void backgroundIsReported();
    void sleepIsNoTimeInBackground();
    void switchedOffChecksStillLock();

private:
    FriendWindow &anna() { return *friends_->anna; }
    FriendWindow &ben() { return *friends_->ben; }
    void pass(room::milliseconds duration = {}) { friends_->pass(duration); }
    void restartBen(bool isPhone = false)
    {
        friends_->ben.reset(); // As after a crash, nobody says goodbye.
        friends_->rooms.time.advance(0s);
        friends_->ben = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider(), isPhone);
        QVERIFY(friends_->ben->window());
    }
    void interrupt()
    {
        friends_->rooms.reachable = false;
        friends_->rooms.cut();
        pass(1s);
    }
    // Tries every way to help in this window. What the board shows has to stay.
    void checkLocked(FriendWindow &app);

    std::unique_ptr<CountedEngines> engines_;
    std::unique_ptr<TwoFriends> friends_;
};

void TestFriendLock::checkLocked(FriendWindow &app)
{
    const int enginesBefore = engines_->count;
    const int movesBefore = app.moves();
    const QString boardBefore = app.board();
    QVERIFY(app.analysis()->isLocked());
    QVERIFY(app.coach()->state() == Coach::Locked);
    QVERIFY(!app.singleton<BestMove>("BestMove")->isActive());

    // Menu, if the window has one
    if (QQuickItem *bar = app.item("AppMenuBar")) {
        const auto menus = QQmlExpression(qmlContext(bar), bar, "[...Array(count).keys()].map(i => menuAt(i).title)").evaluate().toStringList();
        QCOMPARE(menus, QStringList({"&Datei", "&Partie", "&Ansicht"}));
        QObject *commands = bar->property("commands").value<QObject *>();
        for (const char *name : {"newGame", "open", "input", "example", "results", "filter", "analyze", "keyMove", "betterMove",
                                 "lines", "bestMove", "bar", "coach", "overview", "analysisSettings", "stockfish"})
            QVERIFY2(!commands->property(name).value<QObject *>()->property("enabled").toBool(), name);
    }
    // Shortcuts
    app.activate();
    app.window()->contentItem()->forceActiveFocus();
    QGuiApplication::clipboard()->setText(kPgn);
    for (const Qt::Key key : {Qt::Key_A, Qt::Key_V, Qt::Key_B, Qt::Key_C, Qt::Key_U, Qt::Key_N, Qt::Key_W})
        QTest::keyClick(app.window(), key);
    QTest::keyClick(app.window(), Qt::Key_B, Qt::ShiftModifier);
    for (const Qt::Key key : {Qt::Key_N, Qt::Key_O, Qt::Key_L, Qt::Key_V, Qt::Key_B, Qt::Key_G, Qt::Key_F, Qt::Key_E})
        QTest::keyClick(app.window(), key, Qt::ControlModifier);
    QTest::keyClick(app.window(), Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
    // Views
    const QString view = app.view();
    for (const char *name : {"analysis", "friend"}) {
        app.window()->setProperty("view", name);
        app.window()->grabWindow();
        for (const char *type : {"EvaluationBar", "CoachPanel", "CoachBubble", "EngineLines", "GameOverview", "EvaluationGraph",
                                 "AnalysisStatus", "PreviewBoard"})
            QVERIFY2(!app.item(type), type);
    }
    app.window()->setProperty("view", view);
    QVERIFY(!app.itemWithText("Partie laden") || !app.itemWithText("Partie laden")->parentItem()->isEnabled());

    // Files and texts: dropped, opened last, as an argument, by the system, from the clipboard, from the field
    const QTemporaryDir folder;
    QFile file(folder.filePath("a.pgn"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(kPgn.toUtf8());
    file.close();
    const QUrl url = QUrl::fromLocalFile(file.fileName());
    for (const bool isFile : {true, false}) {
        Dropped dropped(app.window(), isFile ? QList{url} : QList<QUrl>(), isFile ? QString() : kPgn);
        QVERIFY(!dropped.enter());
        dropped.drop();
    }
    app.openArguments({"app", file.fileName()});
    app.loader()->loadFile(url);
    app.loader()->loadText(kPgn);
    app.loader()->loadText("TestPlayer");
    app.loader()->loadClipboard();
    app.loader()->loadExample();
    QFileOpenEvent event(url);
    QCoreApplication::sendEvent(QCoreApplication::instance(), &event);
    // What other apps hand over on a phone
    int reads = 0;
    IncomingGames incoming(app.loader(), [&reads](int, const QString &) { ++reads; });
    for (const QString action : {"android.intent.action.VIEW", "android.intent.action.SEND"}) {
        incoming.receive({action, "content://com.example.files/1", "com.example.files", {}});
        incoming.receive({action, {}, {}, kPgn});
        incoming.receive({action, "file:///a.pgn", {}, {}});
    }
    incoming.receive({"android.intent.action.SEND", {}, {}, "https://www.chess.com/game/live/1"});
    app.loader()->loadContent("a.pgn", kPgn.toUtf8());
    QCOMPARE(reads, 0);
    QCOMPARE(app.view(), view);
    app.waitForLoader();
    app.session()->newGame();

    // The analysis itself
    app.analysis()->start();
    app.analysis()->setFollowsBoard(true);
    app.analysis()->retry();
    QVERIFY(!app.analysis()->position().valid);
    app.analysis()->setFollowsBoard(false);
    QTest::qWait(1);
    QCoreApplication::processEvents();

    QVERIFY(app.analysis()->isLocked());
    QCOMPARE(engines_->count, enginesBefore);
    QCOMPARE(app.analysis()->evaluatedCount(), 0);
    if (!app.game()->isPlaying())
        return; // Another window does. newGame() above was allowed to empty the board.
    QCOMPARE(app.moves(), movesBefore);
    QCOMPARE(app.board(), boardBefore);
    QVERIFY(app.session()->isLive());
}

void TestFriendLock::everyStateIsLocked_data()
{
    QTest::addColumn<QString>("state");
    for (const char *state : {"playing", "phone", "friend away", "interrupted", "wants to come back", "paged back", "draw offered",
                              "returning", "room lost"})
        QTest::newRow(state) << QString::fromLatin1(state);
}

void TestFriendLock::everyStateIsLocked()
{
    QFETCH(QString, state);
    friends_->begin(300);
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    if (state == "phone") {
        ben().resize({375, 812});
        ben().analysis();
    } else if (state == "friend away" || state == "interrupted") {
        interrupt();
    } else if (state == "wants to come back") {
        interrupt();
        ben().press("Neu verbinden …");
    } else if (state == "paged back") {
        ben().session()->goTo(1);
        const auto back = qScopeGuard([this] { ben().session()->goToEnd(); });
        checkLocked(ben());
        return;
    } else if (state == "draw offered") {
        anna().game()->agreeToDraw();
        pass();
    } else if (state == "returning") {
        restartBen();
        QVERIFY(ben().open());
        QCOMPARE(ben().game()->state(), FriendGame::Returning);
    } else if (state == "room lost") {
        friends_->anna.reset();
        friends_->anna = FriendWindow::create(friends_->annasFolder, friends_->rooms.ways(), engines_->provider());
        QVERIFY(anna().open());
        QCOMPARE(anna().game()->state(), FriendGame::RoomLost);
        checkLocked(anna());
        return;
    }
    checkLocked(state == "friend away" ? anna() : ben());
}

void TestFriendLock::runningAnalysisEnds()
{
    ben().load("1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 1-0");
    ben().analysis()->start();
    QTRY_VERIFY(ben().analysis()->evaluatedCount() > 0);
    friends_->begin();
    QCOMPARE(ben().analysis()->evaluatedCount(), 0);
    checkLocked(ben());
}

void TestFriendLock::afterTheGameEverythingIsBack()
{
    friends_->begin();
    friends_->play({{"f2", "f3"}, {"e7", "e5"}, {"g2", "g4"}, {"d8", "h4"}});
    QVERIFY(!ben().analysis()->isLocked());
    QCOMPARE(engines_->count, 0);
    ben().press("Partie analysieren");
    ben().analysis()->start();
    QTRY_VERIFY(ben().analysis()->state() == GameAnalysis::Finished);
    QVERIFY(engines_->count > 0);
    ben().session()->goTo(1);
    QTRY_VERIFY(ben().coach()->state() == Coach::Ready);
    ben().drag("d7", "d5");
    QCOMPARE(ben().session()->game().node(1).children.size(), 2);
    ben().startOver();
    ben().load(kPgn);
    QCOMPARE(ben().moves(), 3);
}

// The other window was open before, with a game that is being analyzed.
void TestFriendLock::secondWindowIsLocked()
{
    const auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    second->load("1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 1-0");
    second->analysis()->start();
    QTRY_VERIFY(second->analysis()->evaluatedCount() > 0);
    friends_->begin();
    QTRY_VERIFY(second->analysis()->isLocked());
    QCOMPARE(second->game()->state(), FriendGame::Elsewhere);
    QCOMPARE(second->moves(), 6);
    QVERIFY(second->shows("Solange du in einem anderen Fenster gegen einen Freund spielst, ist die Analyse auch hier gesperrt."));
    // Not even own moves, because one could look at the running game with them.
    second->session()->goToEnd();
    second->clickMove("b5", "a4");
    second->drag("b5", "a4");
    second->session()->exploreLine({"b5a4"});
    QCOMPARE(second->session()->game().node(6).children.size(), 0);
    checkLocked(*second);
    // It does not lock the first one in return.
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);

    ben().game()->resign();
    pass();
    QTRY_VERIFY(!second->analysis()->isLocked());
    QCOMPARE(second->game()->state(), FriendGame::Lobby);
    QVERIFY(!ben().analysis()->isLocked());
    second->load(kPgn);
    second->clickMove("e7", "e6");
    QCOMPARE(second->moves(), 3);
    QCOMPARE(second->errors(), QStringList());
}

void TestFriendLock::secondWindowCannotTakePart()
{
    friends_->begin();
    const auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    QCOMPARE(second->game()->state(), FriendGame::Elsewhere);
    second->loader()->loadText(friends_->rooms.newestCode());
    second->game()->enter(friends_->rooms.newestCode());
    second->game()->createRoom(0, 0, FriendGame::White, true);
    second->game()->leave();
    pass();
    QCOMPARE(second->game()->state(), FriendGame::Elsewhere);
    QVERIFY(second->analysis()->isLocked());
    QVERIFY(ben().game()->isPlaying());
    second->window()->setProperty("view", "friend");
    QVERIFY(second->shows("In einem anderen Fenster läuft gerade deine Partie gegen einen Freund. Bis sie zu Ende ist, sind Analyse, Coach und andere Partien auch hier gesperrt."));
    QCOMPARE(second->errors(), QStringList());
}

// It is locked before anything can be loaded.
void TestFriendLock::newWindowDuringAGame()
{
    friends_->begin();
    const QTemporaryDir folder;
    QFile file(folder.filePath("a.pgn"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(kPgn.toUtf8());
    file.close();
    const auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->analysis()->isLocked());
    second->openArguments({"app", file.fileName()});
    second->waitForLoader();
    QCOMPARE(second->moves(), 0);
    QVERIFY(second->open());
    checkLocked(*second);
}

void TestFriendLock::onlyOneWindowHasARoom()
{
    friends_->createRoom();
    const auto second = FriendWindow::create(friends_->annasFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    // No game is running yet, so nothing is locked.
    QVERIFY(!second->analysis()->isLocked());
    second->window()->setProperty("view", "friend");
    second->press("Raum erstellen");
    QCOMPARE(second->game()->state(), FriendGame::Lobby);
    QVERIFY(second->shows("In einem anderen Fenster ist schon ein Raum offen. Spiele dort oder schließe den Raum zuerst."));
    second->game()->enter(friends_->rooms.newestCode());
    QCOMPARE(second->game()->state(), FriendGame::Lobby);
    anna().game()->leave();
    second->press("Raum erstellen");
    QCOMPARE(second->game()->state(), FriendGame::Inviting);
}

void TestFriendLock::guestComesBackAfterARestart()
{
    friends_->begin(300, 2);
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    restartBen();
    // From the first moment, with the board as it was
    QVERIFY(ben().analysis()->isLocked());
    QVERIFY(ben().game()->isPlaying());
    QVERIFY(ben().open());
    QCOMPARE(ben().game()->state(), FriendGame::Returning);
    QCOMPARE(ben().view(), "friend");
    QVERIFY(ben().shows("Zurück zur Partie"));
    QCOMPARE(ben().moves(), 3);
    QCOMPARE(ben().game()->friendName(), "Anna");
    QCOMPARE(ben().item("Board")->property("flipped").toBool(), true);
    ben().clickMove("b8", "c6");
    QCOMPARE(ben().moves(), 3);
    pass(20s);
    QVERIFY(ben().analysis()->isLocked());

    // An invitation to another room does not help.
    ben().game()->enter(MemoryRooms::unknownCode());
    QCOMPARE(ben().game()->textProblem(), "Das ist ein anderer Raum.");
    QCOMPARE(ben().game()->state(), FriendGame::Returning);
    QGuiApplication::clipboard()->setText(anna().game()->outgoing());
    ben().press("Aus Zwischenablage einfügen");
    pass(10s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().game()->isConnected());
    friends_->play({{"b8", "c6"}, {"f1", "b5"}});
    QCOMPARE(QString::fromUtf8(ben().session()->game().header("Black")), "Ben");
    anna().game()->resign();
    pass();
    QVERIFY(!ben().analysis()->isLocked());
    QVERIFY(!QFile::exists(friends_->bensFolder.seatFile()));
}

// A game that was analyzed before comes back as well, but only below, and without lifting the lock for a moment.
void TestFriendLock::phoneIsClosedDuringAGame_data()
{
    QTest::addColumn<bool>("unsaved");
    QTest::newRow("saved game before") << false;
    QTest::newRow("own moves before") << true;
}

void TestFriendLock::phoneIsClosedDuringAGame()
{
    QFETCH(bool, unsaved);
    restartBen(true);
    QVERIFY(ben().open({393, 852}));
    ben().load("[White \"Clara\"]\n\n1. d4 d5 2. c4 1-0");
    ben().session()->goToEnd();
    if (unsaved)
        ben().drag("e7", "e6");
    friends_->begin(300, 2);
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    emit qGuiApp->applicationStateChanged(Qt::ApplicationInactive);
    pass();
    for (int i = 0; i < 2; ++i) {
        restartBen(true);
        QVERIFY(ben().analysis()->isLocked());
        QCOMPARE(ben().moves(), 3);
        QVERIFY(ben().session()->isLive());
        QCOMPARE(ben().session()->coversMoves(), unsaved);
        QVERIFY(ben().open({393, 852}));
        QCOMPARE(ben().game()->state(), FriendGame::Returning);
        QCOMPARE(ben().view(), "friend");
    }
    checkLocked(ben());
    QCOMPARE(ben().session()->coversMoves(), unsaved);
    QCOMPARE(ben().window()->property("viewToKeep").toString(), "analysis"); // where the game is, once it is over

    ben().game()->enter(anna().game()->outgoing());
    pass(10s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    friends_->play({{"b8", "c6"}});
    ben().game()->resign();
    pass();
    QVERIFY(!ben().analysis()->isLocked());
    ben().session()->markSaved();
    ben().game()->leave();
    QCOMPARE(ben().session()->white().name, unsaved ? "Clara" : "Anna");
    QCOMPARE(ben().session()->isModified(), unsaved);
}

// Neither the seat nor the lock comes back, but the game does.
void TestFriendLock::phoneIsClosedAfterAGame()
{
    restartBen(true);
    QVERIFY(ben().open({393, 852}));
    friends_->begin();
    friends_->play({{"f2", "f3"}, {"e7", "e5"}, {"g2", "g4"}, {"d8", "h4"}});
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    restartBen(true); // At once, nothing else has happened since the last move.
    QVERIFY(!ben().analysis()->isLocked());
    QVERIFY(ben().open({393, 852}));
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
    QCOMPARE(ben().view(), "analysis"); // where the game is
    QCOMPARE(ben().moves(), 4);
    QVERIFY(ben().session()->isOnlyHere());
    QVERIFY(ben().analysis()->isRated());
}

// The friend sends the new invitation with a messenger, and the player shares it with the app.
void TestFriendLock::sharedInvitationLeadsBack()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    restartBen(true);
    QVERIFY(ben().open({393, 852}));
    IncomingGames incoming(ben().loader(), [](int, const QString &) { });
    incoming.receive({"android.intent.action.SEND", {}, {}, "Komm zurück: " + anna().game()->outgoing()});
    pass(10s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().analysis()->isLocked());
}

void TestFriendLock::guestGivesUpAfterARestart()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    restartBen();
    QVERIFY(ben().open());
    ben().press("Partie verlassen …");
    QTRY_VERIFY(ben().shows("Weiterspielen"));
    ben().press("Partie verlassen");
    QVERIFY(!ben().analysis()->isLocked());
    QVERIFY(!QFile::exists(friends_->bensFolder.seatFile()));
    QVERIFY(ben().shows("Du hast die Partie verlassen. Für Anna zählt sie als aufgegeben."));
    ben().press("Partie analysieren");
    QVERIFY(ben().analysis()->isRated());
    QCOMPARE(ben().moves(), 2);
    restartBen();
    QVERIFY(!ben().analysis()->isLocked());
}

void TestFriendLock::waitingTooLongAfterARestart()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    restartBen();
    QVERIFY(ben().open());
    pass(5min);
    QVERIFY(ben().analysis()->isLocked());
    pass(1min);
    QVERIFY(!ben().analysis()->isLocked());
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(ben().shows("Dein Freund war über fünf Minuten lang nicht erreichbar, deshalb ist die Partie ohne Ergebnis zu Ende. Verabredet euch für eine neue."));
    ben().press("Partie analysieren");
    QVERIFY(ben().analysis()->isRated());
}

void TestFriendLock::hostCannotComeBackAfterARestart()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    friends_->anna.reset();
    friends_->anna = FriendWindow::create(friends_->annasFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(anna().analysis()->isLocked());
    QVERIFY(anna().open());
    QCOMPARE(anna().game()->state(), FriendGame::RoomLost);
    QVERIFY(anna().shows("Unterbrochene Partie"));
    pass(10min);
    QVERIFY(anna().analysis()->isLocked());
    anna().press("Partie beenden");
    QVERIFY(!anna().analysis()->isLocked());
    QCOMPARE(anna().game()->state(), FriendGame::Over);
    QVERIFY(anna().shows("Der Raum war in dieser App und wurde mit ihr geschlossen. Deshalb hat die Partie kein Ergebnis."));
    anna().press("Partie analysieren");
    QVERIFY(anna().analysis()->isRated());
    QCOMPARE(anna().moves(), 2);
    QVERIFY(!QFile::exists(friends_->annasFolder.seatFile()));
}

void TestFriendLock::otherWindowTakesOverAfterACrash()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    const auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    QCOMPARE(second->game()->state(), FriendGame::Elsewhere);
    friends_->ben.reset();
    QTRY_COMPARE(second->game()->state(), FriendGame::Returning);
    QVERIFY(second->analysis()->isLocked());
    pass();
    second->game()->enter(anna().game()->outgoing());
    pass(10s);
    QCOMPARE(second->game()->state(), FriendGame::Playing);
    second->clickMove("e7", "e5");
    pass();
    QCOMPARE(anna().moves(), 2);
    QCOMPARE(second->errors(), QStringList());
}

// The page of an earlier game is still open there, but it must not become free for a moment.
void TestFriendLock::windowWithAFinishedGameTakesOver()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    anna().game()->leave();
    QTRY_VERIFY(!anna().game()->isClosing());
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QVERIFY(!ben().game()->isRoomOpen());

    auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    friends_->createRoom();
    second->game()->setName("Ben");
    second->game()->enter(anna().game()->outgoing());
    pass();
    second->game()->join();
    pass();
    QCOMPARE(second->game()->state(), FriendGame::Playing);
    QTRY_COMPARE(ben().game()->state(), FriendGame::Elsewhere);
    bool wasFree = false;
    connect(ben().analysis(), &GameAnalysis::lockedChanged, this, [&] { wasFree = wasFree || !ben().analysis()->isLocked(); });
    second.reset();
    QTRY_COMPARE(ben().game()->state(), FriendGame::Returning);
    QVERIFY(!wasFree);
    disconnect(ben().analysis(), nullptr, this, nullptr);
}

void TestFriendLock::damagedSeatLocksNothing_data()
{
    QTest::addColumn<QByteArray>("content");
    const QByteArray secret = room::createSecret();
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("nonsense") << QByteArray("\x01\xff{");
    QTest::newRow("no token") << QByteArray("{\"secret\":\"" + secret + "\"}");
    QTest::newRow("wrong types") << QByteArray("{\"secret\":1,\"token\":[],\"game\":{}}");
    QTest::newRow("short token") << QByteArray("{\"secret\":\"" + secret + "\",\"token\":\"abc\"}");
}

void TestFriendLock::damagedSeatLocksNothing()
{
    QFETCH(QByteArray, content);
    QFile file(friends_->bensFolder.seatFile());
    QVERIFY(QDir().mkpath(QFileInfo(file).path()) && file.open(QIODevice::WriteOnly));
    file.write(content);
    file.close();
    restartBen();
    QVERIFY(!ben().analysis()->isLocked());
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
    QVERIFY(!file.exists()); // Nobody could ever use it.
}

// Another window has crashed during the next game, and this one still shows the last one.
void TestFriendLock::takingOverKeepsTheFinishedGame()
{
    ben().load("1. d4 d5 *");
    ben().session()->goToEnd();
    ben().drag("c2", "c4");
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}, {"g1", "f3"}});
    ben().game()->resign();
    pass();
    anna().game()->leave();
    QTRY_VERIFY(!anna().game()->isClosing());
    pass();
    auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    friends_->createRoom();
    second->game()->setName("Ben");
    second->game()->enter(anna().game()->outgoing());
    pass();
    second->game()->join();
    pass();
    QCOMPARE(second->game()->state(), FriendGame::Playing);
    second.reset();
    QTRY_COMPARE(ben().game()->state(), FriendGame::Returning);
    QCOMPARE(ben().moves(), 0);
    ben().game()->enter(friends_->rooms.newestCode());
    pass(10s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    // Closing asks about each of them.
    ben().window()->close();
    QTRY_VERIFY(ben().shows("Partie beenden und schließen"));
    ben().press("Partie beenden und schließen");
    QTRY_VERIFY(ben().shows("Deine Partie gegen einen Freund ist noch nicht gespeichert und geht sonst verloren."));
    QCOMPARE(ben().moves(), 3);
    ben().press("Verwerfen");
    QTRY_VERIFY(ben().shows("Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren."));
    ben().press("Verwerfen");
    QTRY_VERIFY(!ben().window()->isVisible());
}

// The game against the friend is not lost by closing this window, but the moves below it would be.
void TestFriendLock::ownMovesBelowAGameOpenedElsewhere()
{
    ben().load("1. d4 d5 *");
    ben().session()->goToEnd();
    ben().drag("c2", "c4");
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    const DataFolder other;
    QVERIFY(QDir().mkpath(QFileInfo(other.seatFile()).path()));
    QVERIFY(QFile::copy(friends_->bensFolder.seatFile(), other.seatFile()));
    const auto copy = FriendWindow::create(other, friends_->rooms.ways(), engines_->provider());
    QVERIFY(copy->open());
    copy->game()->enter(friends_->rooms.newestCode());
    pass(10s);
    QVERIFY(ben().game()->isTakenOver());

    ben().window()->close();
    QTRY_VERIFY(ben().shows("Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren."));
    QVERIFY(ben().analysis()->isLocked());
    ben().press("Abbrechen");
    QTRY_VERIFY(!ben().shows("Verwerfen"));
    // Everything is as before, and the game can come back here.
    QCOMPARE(ben().view(), "friend");
    QCOMPARE(ben().moves(), 1);
    checkLocked(ben());
    ben().press("Hierher zurückholen");
    pass(1s);
    friends_->play({{"e7", "e5"}});
    copy->press("Hierher zurückholen");
    pass(1s);
    QVERIFY(ben().game()->isTakenOver());

    ben().window()->close();
    QTRY_VERIFY(ben().shows("Verwerfen"));
    ben().press("Verwerfen");
    QTRY_VERIFY(!ben().window()->isVisible());
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Playing);
    QCOMPARE(copy->errors(), QStringList());
}

// Two games with different friends, one after the other in two windows
void TestFriendLock::otherFriendAfterTakingOver()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    QCOMPARE(ben().game()->friendName(), "Anna");
    anna().game()->leave();
    QTRY_VERIFY(!anna().game()->isClosing());
    pass();

    auto second = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(second->open());
    friends_->createRoom();
    anna().game()->leave();
    QTRY_VERIFY(!anna().game()->isClosing());
    anna().game()->setName("Clara");
    anna().game()->createRoom(0, 0, FriendGame::White, true);
    pass();
    second->game()->setName("Ben");
    second->game()->enter(anna().game()->outgoing());
    pass();
    second->game()->join();
    pass();
    QCOMPARE(second->game()->state(), FriendGame::Playing);
    second.reset();
    QTRY_COMPARE(ben().game()->state(), FriendGame::Returning);
    QCOMPARE(ben().game()->friendName(), "Clara");
}

// The seat has to be given up first, and the app says so.
void TestFriendLock::invitationDuringALostGame()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    friends_->anna.reset();
    friends_->anna = FriendWindow::create(friends_->annasFolder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(anna().open());
    QCOMPARE(anna().game()->state(), FriendGame::RoomLost);
    anna().game()->agreeToRematch(); // Nothing to agree to
    anna().load(MemoryRooms::unknownCode());
    const QString answer = "Beende zuerst deine unterbrochene Partie. Danach kannst du die Einladung annehmen.";
    QCOMPARE(anna().game()->textProblem(), answer);
    QVERIFY(anna().shows(answer));
    QCOMPARE(anna().game()->state(), FriendGame::RoomLost);
    QVERIFY(anna().analysis()->isLocked());
    anna().game()->leave();
    anna().game()->agreeToRematch();
    QCOMPARE(anna().game()->state(), FriendGame::Over);
}

void TestFriendLock::unwritableFolder_data()
{
    QTest::addColumn<QString>("obstacle");
    QTest::newRow("no folder for the app") << QString();
    QTest::newRow("no place for the mark of a room") << QStringLiteral("/open-rooms");
    QTest::newRow("no place for the mark of a game") << QStringLiteral("/running-games");
}

// Other windows would not know about the game, so there is none.
void TestFriendLock::unwritableFolder()
{
    QFETCH(QString, obstacle);
    const DataFolder folder;
    const QString data = QFileInfo(folder.seatFile()).path();
    QVERIFY(QDir().mkpath(QFileInfo(data + obstacle).path()));
    // A file in its place, because the rights of folders do not stop an administrator.
    QFile file(data + obstacle);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const auto app = FriendWindow::create(folder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(app->open());
    app->game()->setName("Clara");
    app->window()->setProperty("view", "friend");
    app->game()->createRoom(0, 0, FriendGame::White, true);
    QCOMPARE(app->game()->state(), FriendGame::Lobby);
    QVERIFY(app->game()->problem().startsWith("Die App darf in ihrem Datenordner nichts speichern"));
    QVERIFY(app->shows(app->game()->problem()));
    friends_->createRoom();
    app->game()->enter(anna().game()->outgoing());
    pass();
    QCOMPARE(app->game()->state(), FriendGame::Lobby);
}

// After a crash, the app would not be locked any more. A folder in place of the file, because the rights of files do
// not stop an administrator.
void TestFriendLock::noGameWithoutAStoredSeat()
{
    const DataFolder folder;
    QVERIFY(QDir().mkpath(folder.seatFile()));
    const auto app = FriendWindow::create(folder, friends_->rooms.ways(), engines_->provider());
    QVERIFY(app->open());
    app->game()->setName("Clara");
    app->window()->setProperty("view", "friend");
    app->game()->createRoom(0, 0, FriendGame::White, true);
    QCOMPARE(app->game()->state(), FriendGame::Lobby);
    QVERIFY(app->game()->problem().startsWith("Die App kann gerade nichts speichern."));
    QVERIFY(app->shows(app->game()->problem()));
    friends_->createRoom();
    app->game()->enter(anna().game()->outgoing());
    pass();
    // Now the guest knows that it is a game and no presentation.
    QCOMPARE(app->game()->state(), FriendGame::Invited);
    app->game()->join();
    QCOMPARE(app->game()->state(), FriendGame::Invited);
    app->window()->grabWindow();
    QVERIFY(app->shows(app->game()->problem()));
    // As soon as there is space, it works.
    QVERIFY(QDir().rmdir(folder.seatFile()));
    app->game()->join();
    pass();
    QCOMPARE(app->game()->state(), FriendGame::Playing);
}

void TestFriendLock::fullDiskWhenAGameBegins_data()
{
    QTest::addColumn<bool>("isHost");
    QTest::newRow("host") << true;
    QTest::newRow("guest") << false;
}

// The invitation was made when there was still space.
void TestFriendLock::fullDiskWhenAGameBegins()
{
    QFETCH(bool, isHost);
    friends_->createRoom();
    friends_->invite();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    QVERIFY(QDir().mkpath((isHost ? friends_->annasFolder : friends_->bensFolder).seatFile()));
    ben().game()->join();
    if (!isHost) {
        QCOMPARE(ben().game()->state(), FriendGame::Invited);
        QVERIFY(ben().game()->problem().startsWith("Die App kann gerade nichts speichern."));
        return;
    }
    pass();
    QTRY_VERIFY(!anna().game()->isPlaying());
    QVERIFY(anna().game()->endText().startsWith("Die App kann gerade nichts speichern."));
    QVERIFY(!anna().analysis()->isLocked());
    pass();
    QVERIFY(!ben().game()->isPlaying());
}

void TestFriendLock::fullDiskDuringAGame()
{
    friends_->begin();
    const QString file = friends_->bensFolder.seatFile();
    QVERIFY(QFile::remove(file));
    QVERIFY(QDir().mkpath(file));
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    pass(1s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QCOMPARE(anna().moves(), 2);
    // It is stored again as soon as that is possible.
    QVERIFY(QDir().rmdir(file));
    friends_->play({{"g1", "f3"}});
    QVERIFY(QFileInfo(file).isFile());
}

void TestFriendLock::fullDiskAfterARestart_data()
{
    QTest::addColumn<int>("space");
    QTest::newRow("less than for a new game") << 32 * 1024;
    QTest::newRow("none") << 0;
}

// The seat is there already, so the player comes back, and nothing is unlocked in any case.
void TestFriendLock::fullDiskAfterARestart()
{
#ifdef Q_OS_LINUX
    QFETCH(int, space);
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit usual{};
    getrlimit(RLIMIT_FSIZE, &usual);
    const auto restore = qScopeGuard([&usual] { setrlimit(RLIMIT_FSIZE, &usual); });
    rlimit little = usual;
    little.rlim_cur = static_cast<rlim_t>(space);
    setrlimit(RLIMIT_FSIZE, &little);
    restartBen(true);
    QVERIFY(ben().analysis()->isLocked());
    pass(1s);
    QVERIFY(ben().analysis()->isLocked());
    if (space > 0)
        QCOMPARE(ben().game()->state(), FriendGame::Returning);
    // With space again, at the latest the next look brings the game back.
    setrlimit(RLIMIT_FSIZE, &usual);
    ben().game()->refreshLock();
    QCOMPARE(ben().game()->state(), FriendGame::Returning);
    QVERIFY(ben().analysis()->isLocked());
#else
    QSKIP("Needs a limit for the size of files");
#endif
}

void TestFriendLock::presentationNeedsNoSeat()
{
    QVERIFY(QDir().mkpath(friends_->annasFolder.seatFile()));
    QVERIFY(QDir().mkpath(friends_->bensFolder.seatFile()));
    anna().session()->setGame(core::readPgn("1. f3 e5 2. g4 Qh4# 0-1").games.at(0));
    anna().game()->setName("Anna");
    anna().game()->present();
    QCOMPARE(anna().game()->problem(), "");
    pass();
    friends_->invite();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    ben().game()->join();
    QCOMPARE(ben().game()->problem(), "");
    pass();
    QVERIFY(ben().game()->isConnected());
}

// Otherwise another window could take a game that has just ended for one that a crash has interrupted.
void TestFriendLock::seatGoesBeforeTheMark()
{
    const QTemporaryDir folder;
    const QString seat = folder.path() + "/friend-game.json";
    FriendGameLock lock(folder.path(), ben().analysis());
    std::atomic<bool> ends = false;
    std::atomic<bool> stops = false;
    std::atomic<int> wrong = 0;
    QString mark;
    QMutex mutex;
    const std::unique_ptr<QThread> watcher(QThread::create([&] {
        while (!stops) {
            if (!ends)
                continue;
            const QMutexLocker locker(&mutex);
            // In this order: whoever sees no mark must not see a seat afterwards.
            if (ends && !QFile::exists(mark) && QFile::exists(seat))
                ++wrong;
        }
    }));
    watcher->start();
    for (int game = 0; game < 300; ++game) {
        lock.setPlaying(true);
        lock.storeSeat({.access = {room::createSecret(), room::createSecret()}});
        {
            const QMutexLocker locker(&mutex);
            const QDir marks(folder.path() + "/running-games", "*.lock");
            mark = marks.filePath(marks.entryList().value(0));
        }
        QVERIFY(QFile::exists(mark) && QFile::exists(seat));
        ends = true;
        lock.setPlaying(false);
        QThread::usleep(50);
        ends = false;
        const QMutexLocker locker(&mutex); // until the watcher has noticed
    }
    stops = true;
    QVERIFY(watcher->wait(10'000));
    QCOMPARE(wrong.load(), 0);
}

void TestFriendLock::seatIsPrivateAndTemporary()
{
    messages.clear();
    const auto before = qInstallMessageHandler(&collect);
    const auto restore = qScopeGuard([before] { qInstallMessageHandler(before); });
    const QString file = friends_->bensFolder.seatFile();
    friends_->begin();
    QVERIFY(QFile::exists(file));
#ifdef Q_OS_UNIX
    QCOMPARE(QFile::permissions(file) & (QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther), QFile::Permissions());
#endif
    QFile seat(file);
    QVERIFY(seat.open(QIODevice::ReadOnly));
    const QString content = QString::fromUtf8(seat.readAll());
    QVERIFY(content.contains(friends_->rooms.newestSecret()));
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    interrupt();
    friends_->rooms.reachable = true;
    pass(10s);
    ben().game()->resign();
    pass();
    QVERIFY(!QFile::exists(file));
    // Nothing of it is left anywhere, neither in a file nor in the log.
    QDirIterator files(friends_->bensFolder.path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        QFile left(files.next());
        QVERIFY(left.open(QIODevice::ReadOnly));
        QVERIFY(!left.readAll().contains(friends_->rooms.newestSecret().toLatin1()));
    }
    const QString token = content.section("\"token\":\"", 1).section('"', 0, 0);
    QVERIFY(token.size() > 10);
    for (const QString &message : std::as_const(messages))
        QVERIFY(!message.contains(friends_->rooms.newestSecret()) && !message.contains(token));
}

// Somebody has copied the file to another computer.
void TestFriendLock::openedElsewhere()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    const DataFolder other;
    QVERIFY(QDir().mkpath(QFileInfo(other.seatFile()).path()));
    QVERIFY(QFile::copy(friends_->bensFolder.seatFile(), other.seatFile()));
    const auto copy = FriendWindow::create(other, friends_->rooms.ways(), engines_->provider());
    QVERIFY(copy->open());
    copy->game()->enter(friends_->rooms.newestCode());
    pass(10s);
    QCOMPARE(copy->game()->state(), FriendGame::Playing);

    // The game goes on there, so nothing is free here.
    QVERIFY(ben().game()->isTakenOver());
    QVERIFY(ben().shows("Hierher zurückholen"));
    ben().clickMove("e7", "e5");
    ben().game()->leave();
    checkLocked(ben());
    QCOMPARE(anna().moves(), 1);

    ben().press("Hierher zurückholen");
    pass(1s);
    QVERIFY(!ben().game()->isTakenOver());
    QVERIFY(copy->game()->isTakenOver());
    friends_->play({{"e7", "e5"}});
    // This window can be closed without a question, and the game goes on.
    copy->window()->close();
    QVERIFY(!copy->window()->isVisible());
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Playing);
    QCOMPARE(copy->errors(), QStringList());
}

void TestFriendLock::backgroundIsReported()
{
    const auto setInFront = [](bool inFront) {
        emit qGuiApp->applicationStateChanged(inFront ? Qt::ApplicationActive : Qt::ApplicationInactive);
    };
    setInFront(false); // Before the game it does not matter.
    pass(30s);
    setInFront(true);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    setInFront(false);
    pass(65s);
    setInFront(true);
    pass(20s);
    anna().game()->resign();
    pass();
    // Both apps of this test are one process, so it concerns both.
    const QStringList expected{"Deine App: 1-mal im Hintergrund, zusammen 1:05", "App von Anna: 1-mal im Hintergrund, zusammen 1:05"};
    QCOMPARE(ben().game()->fairPlayHints(), expected);
    for (const QString &line : expected)
        QVERIFY(ben().shows(line));
    QVERIFY(ben().shows("Das ist den Apps aufgefallen. Dafür gibt es viele harmlose Gründe, zum Beispiel einen Anruf oder eine langsame Verbindung."));
}

// Whoever closes the laptop has not looked anything up on it.
void TestFriendLock::sleepIsNoTimeInBackground()
{
    SimulatedTime time;
    ForegroundWatch watch(time);
    emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
    const room::milliseconds before = watch.timeInBackground();
    emit qGuiApp->applicationStateChanged(Qt::ApplicationInactive);
    time.advance(3s);
    time.sleep(1h);
    time.advance(2s);
    QCOMPARE(watch.timeInBackground() - before, 5s);
    emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
    time.advance(1min);
    QCOMPARE(watch.timeInBackground() - before, 5s);
}

void TestFriendLock::switchedOffChecksStillLock()
{
    friends_->begin(0, 0, false);
    checkLocked(ben());
    anna().game()->resign();
    pass();
    QVERIFY(!ben().game()->isFairPlayReported());
    QVERIFY(ben().shows("In diesem Raum waren die Prüfungen ausgeschaltet."));
}

int main(int argc, char **argv)
{
    return runAppTest<TestFriendLock>(argc, argv);
}
#include "tst_friend_lock.moc"
