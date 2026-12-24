// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend_window.h"

#include "core/notation/pgn_reader.h"
#include "friend/friend_game_archive.h"
#include "load/game_saver.h"
#include "load/recent_games.h"

#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>

using namespace std::chrono_literals;

// No game against a friend gets lost unnoticed: kept by the app if the user wants that, otherwise asked about.
class TestFriendSaving : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QSettings().clear();
        friends_ = std::make_unique<TwoFriends>();
        QSettings().remove("friend/keepsGames"); // TwoFriends has already answered.
    }
    void cleanup()
    {
        const QStringList errors = friends_->errors();
        friends_.reset();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    }

    void asksBeforeTheFirstRoom();
    void asksBeforeTheFirstInvitation();
    void switchAndReset();
    void everyEndIsKept_data();
    void everyEndIsKept();
    void nothingToKeep();
    void neverTwice_data();
    void neverTwice();
    void beginningSurvivesARestart();
    void everyRematchHasItsFile();
    void fileNames_data();
    void fileNames();
    void failureIsShown();
    void listStaysLocked();
    void savedDuringTheGame_data();
    void savedDuringTheGame();
    void quittingAsksAboutTheGame();
    void leavingAsksIfAnotherGameComesBack_data();
    void leavingAsksIfAnotherGameComesBack();
    void loadingAsksAboutTheGame();
    void rematchDoesNotAsk();

private:
    FriendWindow &anna() { return *friends_->anna; }
    FriendWindow &ben() { return *friends_->ben; }
    void pass(room::milliseconds duration = {}) { friends_->pass(duration); }
    static void keepGames(bool keeps) { QSettings().setValue("friend/keepsGames", keeps); }
    static QStringList filesOf(const DataFolder &folder)
    {
        return QDir(folder.path() + "/SchachAnalyse/SchachAnalyse/friend-games").entryList(QDir::Files | QDir::Hidden, QDir::Name);
    }
    static QString pathOf(const DataFolder &folder, const QString &name)
    {
        return folder.path() + "/SchachAnalyse/SchachAnalyse/friend-games/" + name;
    }
    static core::Game read(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            qFatal("No such file: %s", qPrintable(path));
        const core::PgnContent content = core::readPgn(file.readAll().toStdString());
        if (content.games.size() != 1 || !content.issues.empty())
            qFatal("Not exactly one game");
        return content.games.front();
    }
    void restart(std::unique_ptr<FriendWindow> &app, const DataFolder &folder)
    {
        app.reset();
        friends_->rooms.time.advance(0s);
        app = FriendWindow::create(folder, friends_->rooms.ways());
        if (!app->open())
            qFatal("The window does not open");
    }
    void interrupt()
    {
        friends_->rooms.reachable = false;
        friends_->rooms.cut();
        pass(1s);
    }

    std::unique_ptr<TwoFriends> friends_;
};

void TestFriendSaving::asksBeforeTheFirstRoom()
{
    anna().window()->setProperty("view", "friend");
    anna().game()->setName("Anna");
    for (int i = 0; i < 2; ++i) { // Whoever cancels is asked again.
        anna().press("Raum erstellen");
        QTRY_VERIFY(anna().shows("Partien automatisch sichern?"));
        QCOMPARE(anna().game()->state(), FriendGame::Lobby);
        if (i == 0)
            anna().press("Abbrechen");
        else
            anna().key(Qt::Key_Escape);
        QTRY_VERIFY(!anna().shows("Partien automatisch sichern?"));
        QCOMPARE(anna().game()->state(), FriendGame::Lobby);
        QVERIFY(!anna().singleton<FriendGameArchive>("FriendGameArchive")->isDecided());
    }
    anna().press("5 min");
    anna().press("Raum erstellen");
    QTRY_VERIFY(anna().shows("Automatisch sichern"));
    anna().press("Automatisch sichern");
    QCOMPARE(anna().game()->state(), FriendGame::Inviting);
    QCOMPARE(anna().game()->timeControl(), "5 min"); // It goes on with the same room.
    QVERIFY(anna().singleton<FriendGameArchive>("FriendGameArchive")->isEnabled());
    QTRY_VERIFY(!anna().shows("Partien automatisch sichern?"));
    anna().press("Raum schließen");
    anna().press("Raum erstellen");
    QCOMPARE(anna().game()->state(), FriendGame::Inviting);
}

void TestFriendSaving::asksBeforeTheFirstInvitation()
{
    keepGames(false);
    friends_->createRoom();
    QSettings().remove("friend/keepsGames");
    ben().game()->setName("Ben");
    // Nonsense is refused without a question.
    ben().load("falsch");
    ben().game()->enter("falsch");
    QVERIFY(!ben().game()->isDecisionNeeded());
    ben().load(friends_->rooms.newestCode());
    QTRY_VERIFY(ben().shows("Partien automatisch sichern?"));
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
    ben().press("Abbrechen");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
    ben().load(friends_->rooms.newestCode());
    QTRY_VERIFY(ben().shows("Nicht sichern"));
    ben().press("Nicht sichern");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Invited);
    QCOMPARE(QSettings().value("friend/keepsGames"), QVariant(false));
}

void TestFriendSaving::switchAndReset()
{
    auto *archive = ben().singleton<FriendGameArchive>("FriendGameArchive");
    ben().window()->setProperty("view", "friendSettings");
    ben().press("Partien automatisch sichern");
    QVERIFY(archive->isEnabled() && archive->isDecided());
    ben().press("Partien automatisch sichern");
    QVERIFY(!archive->isEnabled() && archive->isDecided());
    ben().press("Alles auf dieser Seite zurücksetzen");
    QVERIFY(!archive->isDecided());
    // Another window has switched it on.
    ben().window()->setProperty("view", "friend");
    keepGames(true);
    ben().window()->setProperty("view", "friendSettings");
    QVERIFY(FriendWindow::findButton(ben().window()->contentItem(), "Partien automatisch sichern")->property("checked").toBool());
    // The settings of the whole app include it.
    archive->setEnabled(true);
    ben().window()->setProperty("view", "appearance");
    ben().press("Alles zurücksetzen");
    QVERIFY(!archive->isDecided() && !archive->isEnabled());
}

void TestFriendSaving::everyEndIsKept_data()
{
    QTest::addColumn<QString>("end");
    QTest::addColumn<QString>("result");
    for (const auto &[end, result] : {std::pair("checkmate", "0-1"), std::pair("resignation", "1-0"), std::pair("draw", "1/2-1/2"),
                                      std::pair("time", "0-1"), std::pair("host gone", "*"), std::pair("left", "*"),
                                      std::pair("friend away", "1-0"), std::pair("room closed", "0-1"), std::pair("restart, played on", "1-0"),
                                      std::pair("restart, left", "*"), std::pair("restart of the host", "*"), std::pair("window closed", "1-0")})
        QTest::newRow(end) << QString::fromLatin1(end) << QString::fromLatin1(result);
}

// In the app of Ben, unless Anna is the one it is about
void TestFriendSaving::everyEndIsKept()
{
    QFETCH(QString, end);
    keepGames(true);
    friends_->begin(end == "friend away" ? 0 : 300);
    if (end == "checkmate") {
        friends_->play({{"f2", "f3"}, {"e7", "e5"}, {"g2", "g4"}, {"d8", "h4"}});
    } else {
        friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    }
    bool isAnna = false;
    if (end == "resignation") {
        ben().game()->resign();
    } else if (end == "draw") {
        ben().game()->agreeToDraw();
        pass();
        anna().game()->agreeToDraw();
    } else if (end == "time") {
        pass(301s);
    } else if (end == "host gone") {
        interrupt();
        pass(6min);
    } else if (end == "left") {
        interrupt();
        ben().game()->leave();
    } else if (end == "friend away") {
        isAnna = true;
        interrupt();
        pass(301s);
    } else if (end == "room closed") {
        anna().game()->leave();
        anna().game()->leave();
    } else if (end == "restart, played on") {
        restart(friends_->ben, friends_->bensFolder);
        ben().game()->enter(friends_->rooms.newestCode());
        pass(10s);
        friends_->play({{"g1", "f3"}});
        ben().game()->resign();
    } else if (end == "restart, left") {
        restart(friends_->ben, friends_->bensFolder);
        ben().game()->leave();
    } else if (end == "restart of the host") {
        isAnna = true;
        restart(friends_->anna, friends_->annasFolder);
        QCOMPARE(filesOf(friends_->annasFolder), QStringList()); // not before the end
        anna().press("Partie beenden");
    } else if (end == "window closed") {
        isAnna = false;
        ben().window()->close();
        QTRY_VERIFY(ben().shows("Aufgeben und schließen"));
        ben().press("Aufgeben und schließen");
        QTRY_VERIFY(!ben().window()->isVisible()); // without another question
        isAnna = true; // The own result is only known to the host.
    }
    pass();

    FriendWindow &app = isAnna ? anna() : ben();
    const DataFolder &folder = isAnna ? friends_->annasFolder : friends_->bensFolder;
    QCOMPARE(app.game()->state(), FriendGame::Over);
    const QStringList files = filesOf(folder);
    QCOMPARE(files.size(), 1);
    QCOMPARE(app.game()->keptAs(), files.constFirst());
    QVERIFY(files.constFirst().startsWith(QDate::currentDate().toString("yyyy-MM-dd ")));
    QVERIFY(files.constFirst().endsWith(" Anna - Ben.pgn"));
    const core::Game game = read(pathOf(folder, files.constFirst()));
    QCOMPARE(game.mainLine().size(), app.session()->game().mainLine().size());
    QVERIFY(game.isFinished()); // also without a result
    QTEST(QString::fromStdString(std::string(core::toText(game.result()))), "result");
    // It counts as saved and is in the list.
    QVERIFY(!app.session()->isModified());
    QCOMPARE(app.session()->fileName(), files.constFirst());
    QVERIFY(app.singleton<RecentGames>("RecentGames")->names().constFirst().startsWith(files.constFirst()));
    app.window()->setProperty("view", "friend");
    QVERIFY(app.shows("Automatisch gesichert als „" + files.constFirst() + "“. Du findest die Partie unter „Zuletzt geöffnet“."));
    QVERIFY(!FriendWindow::findButton(app.window()->contentItem(), "Als PGN speichern …"));
    app.press("Partie analysieren");
    app.window()->close();
    QTRY_VERIFY(!app.window()->isVisible());
    // Another start does not write it again.
    if (!isAnna) {
        restart(friends_->ben, friends_->bensFolder);
        QCOMPARE(filesOf(folder).size(), 1);
        ben().singleton<RecentGames>("RecentGames")->open(0);
        ben().waitForLoader();
        QVERIFY(ben().analysis()->isRated());
    }
}

void TestFriendSaving::nothingToKeep()
{
    keepGames(true);
    friends_->begin();
    ben().game()->resign();
    pass();
    QCOMPARE(filesOf(friends_->bensFolder), QStringList());
    QVERIFY(!ben().session()->isModified());
    keepGames(false);
    friends_->anna->game()->agreeToRematch();
    friends_->ben->game()->agreeToRematch();
    pass();
    friends_->play({{"e2", "e4"}});
    ben().game()->resign();
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QCOMPARE(filesOf(friends_->bensFolder), QStringList());
    QVERIFY(ben().session()->isModified());
    ben().window()->setProperty("view", "friend");
    QVERIFY(FriendWindow::findButton(ben().window()->contentItem(), "Als PGN speichern …"));
}

void TestFriendSaving::neverTwice_data()
{
    QTest::addColumn<bool>("host");
    QTest::newRow("guest") << false;
    QTest::newRow("host") << true;
}

// The app has crashed after it had written the file, but before it had forgotten the seat.
void TestFriendSaving::neverTwice()
{
    QFETCH(bool, host);
    keepGames(true);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    const DataFolder &folder = host ? friends_->annasFolder : friends_->bensFolder;
    const QTemporaryDir copy;
    QVERIFY(QFile::copy(folder.seatFile(), copy.filePath("seat")));
    ben().game()->resign();
    pass();
    const QStringList files = filesOf(folder);
    QCOMPARE(files.size(), 1);
    std::unique_ptr<FriendWindow> &app = host ? friends_->anna : friends_->ben;
    app.reset();
    friends_->rooms.time.advance(0s);
    QVERIFY(QFile::copy(copy.filePath("seat"), folder.seatFile()));
    app = FriendWindow::create(folder, friends_->rooms.ways());
    QVERIFY(app->open());
    QVERIFY(app->analysis()->isLocked());
    if (!host) {
        app->game()->enter(friends_->rooms.newestCode());
        pass(10s); // The host tells how it has ended.
    } else {
        app->game()->leave();
    }
    QCOMPARE(app->game()->state(), FriendGame::Over);
    QCOMPARE(filesOf(folder), files);
    QCOMPARE(app->game()->keptAs(), files.constFirst());
    // The file with the result stays.
    QVERIFY(read(pathOf(folder, files.constFirst())).result() == core::Result::WhiteWins);
}

// That is how a game is recognized, even hours later.
void TestFriendSaving::beginningSurvivesARestart()
{
    keepGames(true);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    const QString path = friends_->bensFolder.seatFile();
    friends_->ben.reset();
    friends_->rooms.time.advance(0s);
    QFile seat(path);
    QVERIFY(seat.open(QIODevice::ReadWrite));
    QByteArray content = seat.readAll();
    static const QRegularExpression time(QStringLiteral(R"re((\[Time \\")\d\d:\d\d:\d\d)re"));
    const QByteArray earlier = QString::fromUtf8(content).replace(time, QStringLiteral("\\1") + "01:02:03").toUtf8();
    QVERIFY(earlier != content && earlier.size() == content.size());
    seat.seek(0);
    QCOMPARE(seat.write(earlier), earlier.size());
    seat.close();
    friends_->ben = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways());
    QVERIFY(ben().open());
    ben().game()->enter(friends_->rooms.newestCode());
    pass(10s);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    ben().game()->resign();
    pass();
    QCOMPARE(QString::fromUtf8(ben().session()->game().header("Time")), "01:02:03");
    QVERIFY(filesOf(friends_->bensFolder).value(0).contains(" 01-02 "));
}

void TestFriendSaving::everyRematchHasItsFile()
{
    keepGames(true);
    friends_->begin();
    for (int game = 1; game <= 2; ++game) { // in the same minute
        friends_->play({{"e2", "e4"}, {"e7", "e5"}});
        ben().game()->resign();
        pass();
        QCOMPARE(filesOf(friends_->bensFolder).size(), game);
        QCOMPARE(filesOf(friends_->annasFolder).size(), game);
        anna().game()->agreeToRematch();
        ben().game()->agreeToRematch();
        pass();
        QCOMPARE(ben().game()->state(), FriendGame::Playing);
    }
}

void TestFriendSaving::fileNames_data()
{
    QTest::addColumn<QString>("white");
    QTest::addColumn<QString>("name");
    QTest::newRow("usual") << "Anna" << "2026-12-24 18-30 Anna - Ben.pgn";
    QTest::newRow("accents") << "Zoë Müller" << "2026-12-24 18-30 Zoë Müller - Ben.pgn";
    QTest::newRow("other folder") << "../../Anna" << "2026-12-24 18-30 Anna - Ben.pgn";
    QTest::newRow("forbidden on Windows") << "A<n>n:a|?*\"\\" << "2026-12-24 18-30 Anna - Ben.pgn";
    QTest::newRow("nothing left") << "🙂" << "2026-12-24 18-30  - Ben.pgn";
}

void TestFriendSaving::fileNames()
{
    QFETCH(QString, white);
    const DataFolder folder;
    const auto archive = folder.with([] { return std::make_unique<FriendGameArchive>(); });
    core::Game game;
    game.play(core::Move{core::Square::at(4, 1), core::Square::at(4, 3)});
    game.setHeader("White", white.toStdString());
    game.setHeader("Black", "Ben");
    game.setHeader("Date", "2026.12.24");
    game.setHeader("Time", "18:30:05");
    const auto first = archive->add(game);
    QVERIFY(first);
    QTEST(first->url.fileName(), "name");
    QCOMPARE(filesOf(folder), QStringList{first->url.fileName()});
    // The same one again, and another one in the same minute
    QCOMPARE(archive->add(game)->url, first->url);
    game.setHeader("Time", "18:30:59");
    const auto second = archive->add(game);
    QCOMPARE(second->url.fileName(), first->url.fileName().replace(".pgn", " 2.pgn"));
    QCOMPARE(archive->add(game)->url, second->url);
    QCOMPARE(filesOf(folder).size(), 2);
}

void TestFriendSaving::failureIsShown()
{
    keepGames(true);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    // A file is where the folder should be.
    QFile obstacle(friends_->bensFolder.path() + "/SchachAnalyse/SchachAnalyse/friend-games");
    QVERIFY(obstacle.open(QIODevice::WriteOnly));
    ben().game()->resign();
    pass();
    QVERIFY(ben().game()->keepProblem().startsWith("Die Partie ließ sich nicht automatisch sichern."));
    QVERIFY(ben().shows(ben().game()->keepProblem()));
    QVERIFY(ben().session()->isModified());
    QVERIFY(FriendWindow::findButton(ben().window()->contentItem(), "Als PGN speichern …"));
    QVERIFY(!ben().analysis()->isLocked());
    ben().window()->close();
    QTRY_VERIFY(ben().shows("Vor dem Beenden speichern?"));
}

void TestFriendSaving::listStaysLocked()
{
    keepGames(true);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    anna().game()->agreeToRematch();
    ben().game()->agreeToRematch();
    pass();
    auto *recent = ben().singleton<RecentGames>("RecentGames");
    QVERIFY(!recent->names().isEmpty());
    recent->open(0);
    ben().waitForLoader();
    QCOMPARE(ben().moves(), 0);
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().analysis()->isLocked());
}

void TestFriendSaving::savedDuringTheGame_data()
{
    QTest::addColumn<bool>("keeps");
    QTest::newRow("asks") << false;
    QTest::newRow("also kept by the app") << true;
}

// The file only has the beginning then.
void TestFriendSaving::savedDuringTheGame()
{
    QFETCH(bool, keeps);
    keepGames(keeps);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    const QTemporaryDir folder;
    const QUrl file = QUrl::fromLocalFile(folder.filePath("a.pgn"));
    QCOMPARE(ben().singleton<GameSaver>("GameSaver")->save(file), "");
    QVERIFY(!ben().session()->isModified());
    friends_->play({{"g1", "f3"}});
    QVERIFY(ben().session()->isModified());
    QCOMPARE(ben().window()->title(), "a.pgn (geändert) – SchachAnalyse");
    // The end is news as well, even without another move.
    QCOMPARE(ben().singleton<GameSaver>("GameSaver")->save(file), "");
    QVERIFY(!ben().session()->isModified());
    ben().game()->resign();
    pass();
    QVERIFY(ben().session()->isModified());
    QCOMPARE(filesOf(friends_->bensFolder).size(), keeps ? 1 : 0);
    ben().window()->close();
    QTRY_VERIFY(ben().shows("Vor dem Beenden speichern?"));
    ben().press("In „a.pgn“ speichern");
    QTRY_VERIFY(!ben().window()->isVisible());
    const core::Game game = read(file.toLocalFile());
    QCOMPARE(game.mainLine().size(), 4);
    QVERIFY(game.result() == core::Result::WhiteWins);
}

void TestFriendSaving::quittingAsksAboutTheGame()
{
    keepGames(false);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().window()->close();
    QTRY_VERIFY(ben().shows("Aufgeben und schließen"));
    ben().press("Aufgeben und schließen");
    QTRY_VERIFY(ben().shows("Vor dem Beenden speichern?"));
    QVERIFY(ben().shows("Deine Partie gegen einen Freund ist noch nicht gespeichert und geht sonst verloren."));
    ben().press("Abbrechen");
    QTRY_VERIFY(!ben().shows("Vor dem Beenden speichern?"));
    QVERIFY(ben().window()->isVisible());
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Over); // The game is over anyway.
    ben().window()->close();
    QTRY_VERIFY(ben().shows("Verwerfen"));
    ben().press("Verwerfen");
    QTRY_VERIFY(!ben().window()->isVisible());

    // After it was opened in the analysis as well
    anna().press("Partie analysieren");
    QVERIFY(anna().session()->isModified());
    anna().window()->close();
    QTRY_VERIFY(anna().shows("Deine Partie gegen einen Freund ist noch nicht gespeichert und geht sonst verloren."));
    anna().press("Verwerfen");
    QTRY_VERIFY(!anna().window()->isVisible());
}

void TestFriendSaving::leavingAsksIfAnotherGameComesBack_data()
{
    QTest::addColumn<QString>("way");
    QTest::newRow("leaving the room") << QStringLiteral("leave");
    QTest::newRow("quitting") << QStringLiteral("quit");
}

void TestFriendSaving::leavingAsksIfAnotherGameComesBack()
{
    QFETCH(QString, way);
    keepGames(false);
    ben().load("1. d4 d5 *");
    ben().session()->goToEnd();
    ben().drag("c2", "c4");
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    const auto leave = [&] {
        if (way == "leave")
            ben().press("Raum verlassen");
        else
            ben().window()->close();
    };
    leave();
    QTRY_VERIFY(ben().shows("Deine Partie gegen einen Freund ist noch nicht gespeichert und geht sonst verloren."));
    ben().press("Abbrechen");
    QTRY_VERIFY(!ben().shows("Verwerfen"));
    QCOMPARE(ben().game()->state(), FriendGame::Over);
    QCOMPARE(ben().session()->game().result(), core::Result::WhiteWins);
    leave();
    QTRY_VERIFY(ben().shows("Verwerfen"));
    ben().press("Verwerfen");
    // Now the moves from before are back, and nobody has decided about them.
    QTRY_COMPARE(ben().session()->currentNode(), 3);
    QVERIFY(ben().session()->isModified());
    QCOMPARE(ben().game()->state(), FriendGame::Lobby);
    if (way == "leave") {
        ben().window()->close();
    }
    QTRY_VERIFY(ben().shows("Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren."));
    ben().press("Verwerfen");
    QTRY_VERIFY(!ben().window()->isVisible());
}

void TestFriendSaving::loadingAsksAboutTheGame()
{
    keepGames(false);
    ben().load("1. d4 d5 *");
    ben().session()->goToEnd();
    ben().drag("c2", "c4");
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    ben().load("1. c4 *");
    QTRY_VERIFY(ben().shows("Partie speichern?"));
    ben().press("Verwerfen");
    // One question for each of the two
    QTRY_VERIFY(ben().shows("Eigene Züge speichern?"));
    QCOMPARE(ben().session()->currentNode(), 3);
    ben().press("Verwerfen");
    QTRY_COMPARE(ben().moves(), 1);
    QVERIFY(!ben().session()->isModified());
    QTRY_VERIFY(!ben().shows("Verwerfen"));
}

void TestFriendSaving::rematchDoesNotAsk()
{
    keepGames(false);
    friends_->begin();
    friends_->play({{"e2", "e4"}, {"e7", "e5"}});
    ben().game()->resign();
    pass();
    ben().press("Revanche");
    anna().press("Revanche");
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(!ben().shows("Verwerfen"));
    QVERIFY(!ben().session()->isModified());
    QVERIFY(!ben().session()->coversMoves()); // It does not come back like own moves.
}

int main(int argc, char **argv)
{
    return runAppTest<TestFriendSaving>(argc, argv);
}
#include "tst_friend_saving.moc"
