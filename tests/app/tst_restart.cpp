// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "tests/core/same_game.h"
#include "wide_font.h"

#include "analysis/game_analysis.h"
#include "core/notation/pgn_reader.h"
#include "game/running_game.h"
#include "game/session_keeper.h"

#include <QCryptographicHash>
#include <QFile>
#include <QKeyEvent>
#include <QPointingDevice>
#include <QScopeGuard>

#ifdef Q_OS_LINUX
#include <csignal>
#include <sys/resource.h>
#endif

namespace {

// Comments, clock times, symbols, nested variations, and one after the last move
const auto kGame = QStringLiteral("[White \"Anna\"]\n[Black \"Zoë \\\"Z\\\"\"]\n[Date \"2026.12.25\"]\n[Annotator \"x\"]\n\n"
                                  "{Anfang} 1. e4 {[%clk 0:05:00] gut} e5 $1 (1... c5 {sizilianisch} 2. Nf3 (2. c3 d5) 2... d6) 2. Nf3 Nc6 (2... d6) 3. Bb5 a6 (3... a6 4. Ba4 Nf6) *");

const auto kAfterE4 = QStringLiteral("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR");

QByteArray withChecksum(const QByteArray &content)
{
    return QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex() + '\n' + content;
}

} // namespace

// Phones close the app whenever they want. At every start, everything is as it was.
class TestRestart : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everythingComesBack();
    void positionWithoutAGame();
    void smallChangesAreStoredSoon();
    void leavingTheForegroundStoresAtOnce();
    void gamesBelowComeBack();
    void questionsDoNotLoseGames();
    void endOfAGameAgainstAFriend();
    void everyViewComesBack_data();
    void everyViewComesBack();
    void noAnalysisStarts();
    void openedFileWins();
    void damagedFiles_data();
    void damagedFiles();
    void crashesDoNotRepeatForever();
    void quickStartsAreNoCrashes();
    void oneBadGameLosesNoOther();
    void unwritableCounter();
    void fullDiskAtTheStart();
    void nothingIsStoredBeforeTheOldFileIsSafe();
    void filesAsideAreLimited();
    void lostGamesAreUnsaved_data();
    void lostGamesAreUnsaved();
    void noticeDependsOnTheFiles();
    void noticeWithoutAFileAside();
    void lostGamesCanBeOpenedLater();
    void lostGamesCanBeDeleted();
    void doubleTapDeletesNothing();
    void failedDeletionIsTold();
    void newNamesAreAnnouncedAgain();
    void namesThatAreGoneAreForgotten();
    void filesThatCannotBeReadNow();
    void nothingUnreadIsTakenForACopy();
    void unreadableFilesCanOnlyBeDeleted();
    void lostGamesAreLockedDuringAGame();
    void entryForLostGamesFits_data();
    void entryForLostGamesFits();
    void onlyTheAppCanRead();
    void quittingNeedsNoQuestion();
    void quittingAsksIfStoringFails();
    void oldMarksDoNotLockAPhone();
    void desktopStartsEmpty();

private:
    static QString folder() { return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation); }
    static QString file() { return folder() + "/last-session.json"; }
    static QByteArray stored()
    {
        QFile content(file());
        return content.open(QIODevice::ReadOnly) ? content.readAll() : QByteArray();
    }
    void write(const QByteArray &content)
    {
        QVERIFY(QDir().mkpath(folder()));
        QFile target(file());
        QVERIFY(target.open(QIODevice::WriteOnly));
        QCOMPARE(target.write(content), content.size());
    }
    static QStringList namesAside() { return QDir(folder()).entryList({"last-session.aside-*"}, QDir::Files); }
    // Contents of the files that were put aside
    static QByteArrayList aside()
    {
        QByteArrayList contents;
        for (const QString &name : namesAside()) {
            QFile content(folder() + '/' + name);
            contents << (content.open(QIODevice::ReadOnly) ? content.readAll() : QByteArray());
        }
        return contents;
    }
    QString notice() { return app_->singleton<SessionKeeper>("SessionKeeper")->notice(); }
    void setState(Qt::ApplicationState state) { emit qGuiApp->applicationStateChanged(state); }
    // The user leaves the app, and the system closes it without a word.
    void restart()
    {
        setState(Qt::ApplicationInactive);
        setState(Qt::ApplicationSuspended);
        kill();
        start();
    }
    void kill()
    {
        if (app_)
            QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
        app_.reset();
    }
    void start()
    {
        app_ = AppWindow::phone();
        QVERIFY(app_->open({412, 915}));
    }
    // As if an earlier start had put this aside, and the user had closed the message about it
    void startWithLost(const QByteArray &games)
    {
        kill();
        write(withChecksum(R"({"version":2,"games":)" + games + "}"));
        start();
        app_->singleton<SessionKeeper>("SessionKeeper")->dismissNotice();
        restart();
        QCOMPARE(notice(), "");
        app_->window()->setProperty("view", "load");
    }
    // Wherever it is on the page
    void press(const QString &text)
    {
        QTRY_VERIFY2(app_->itemWithText(text), qPrintable(text));
        QQuickItem *button = app_->itemWithText(text);
        app_->window()->grabWindow();
        button->setFocus(false);
        button->forceActiveFocus(Qt::TabFocusReason); // scrolls to it
        app_->click(button);
    }
    QString view() { return app_->window()->property("view").toString(); }
    bool asks() { return app_->itemWithText("Verwerfen") != nullptr; }
    // One that was played against a friend and has just ended
    void endFriendGame(const char *pgn)
    {
        app_->session()->beginLive([](const core::Move &) { });
        app_->session()->showLive(core::readPgn(pgn).games.at(0), std::nullopt);
    }

    std::unique_ptr<AppWindow> app_;
};

void TestRestart::init()
{
    QSettings().clear();
    QDir(folder()).removeRecursively();
    start();
}

void TestRestart::cleanup()
{
    kill();
}

void TestRestart::everythingComesBack()
{
    QVERIFY(!app_->session()->isModified());
    app_->loader()->loadContent("Turnier.pgn", kGame.toUtf8());
    app_->waitForLoader();
    app_->session()->goTo(3);
    app_->drag("g1", "h3"); // a move of the user within a variation
    QMetaObject::invokeMethod(app_->item("BoardView"), "flip");
    const core::Game game = app_->session()->game();
    const std::string fen = game.node(static_cast<std::size_t>(app_->session()->currentNode())).position.fen();
    const std::string lastPlayed = game.node(static_cast<std::size_t>(app_->session()->lastPlayedNode())).position.fen();
    QVERIFY(app_->session()->isModified());

    for (int i = 0; i < 3; ++i) { // It stays the same, however often.
        restart();
        const GameSession *session = app_->session();
        QCOMPARE(differenceBetween(session->game(), game), QString());
        QCOMPARE(session->game().node(static_cast<std::size_t>(session->currentNode())).position.fen(), fen);
        QCOMPARE(session->game().node(static_cast<std::size_t>(session->lastPlayedNode())).position.fen(), lastPlayed);
        QVERIFY(session->isModified());
        QVERIFY(!session->isOnlyHere() && !session->isReceived());
        QCOMPARE(session->fileName(), "Turnier.pgn");
        QCOMPARE(app_->item("Board")->property("flipped").toBool(), true);
        QCOMPARE(view(), "analysis");
        QVERIFY(!asks());
    }
    // The game is one like any other.
    app_->session()->returnToGame();
    app_->session()->goForward();
    app_->load("1. d4 *");
    QTRY_VERIFY(asks());
    app_->click(app_->itemWithText("Verwerfen"));
    restart();
    QCOMPARE(app_->session()->game().mainLine().size(), 2);
    QVERIFY(!app_->session()->isModified());
    QCOMPARE(app_->session()->fileName(), "");
}

void TestRestart::positionWithoutAGame()
{
    app_->load("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    restart();
    QCOMPARE(app_->board(), "4k3/8/8/8/8/8/4P3/4K3");
    QVERIFY(!app_->session()->isModified());
    app_->drag("e2", "e4");
    app_->drag("e8", "e7");
    restart();
    QCOMPARE(app_->board(), "8/4k3/8/8/4P3/8/8/4K3");
    QVERIFY(app_->session()->isModified());
    QCOMPARE(app_->session()->lastPlayedNode(), 0);
}

void TestRestart::smallChangesAreStoredSoon()
{
    app_->loadExample();
    app_->session()->goTo(5);
    const QByteArray before = stored();
    QTRY_VERIFY(stored() != before);
    kill(); // without leaving the foreground first
    start();
    QCOMPARE(app_->session()->currentNode(), 5);
    // Nothing changes, nothing is written.
    app_->session()->goTo(6);
    QTRY_VERIFY(!stored().isEmpty());
    auto *keeper = app_->singleton<SessionKeeper>("SessionKeeper");
    QVERIFY(keeper->store());
    QVERIFY(QFile::remove(file()));
    QVERIFY(keeper->store());
    QVERIFY(!QFile::exists(file()));
}

void TestRestart::leavingTheForegroundStoresAtOnce()
{
    app_->loadExample();
    for (const auto state : {Qt::ApplicationInactive, Qt::ApplicationHidden, Qt::ApplicationSuspended}) {
        app_->session()->goForward();
        const QByteArray before = stored();
        setState(state);
        QVERIFY(stored() != before);
        setState(Qt::ApplicationActive);
    }
}

// Own moves below a game against a friend that has ended and is not saved
void TestRestart::gamesBelowComeBack()
{
    app_->load("[White \"Clara\"]\n\n1. d4 d5 *");
    app_->session()->goToEnd();
    app_->drag("c2", "c4");
    endFriendGame("[White \"Anna\"]\n[Black \"Ben\"]\n[Date \"2026.12.25\"]\n[Time \"10:00:00\"]\n\n1. e4 e5 1-0");
    restart();
    QCOMPARE(app_->session()->white().name, "Anna");
    QVERIFY(app_->session()->isOnlyHere());
    QVERIFY(!app_->session()->isLive()); // The room is gone, so it is a game like any other.
    QVERIFY(app_->session()->coversMoves());
    // Every one of them is still asked about.
    app_->load("1. a3 *");
    QTRY_VERIFY(app_->itemWithText("Deine Partie gegen einen Freund ist noch nicht gespeichert und geht sonst verloren."));
    app_->click(app_->itemWithText("Verwerfen"));
    QTRY_VERIFY(app_->itemWithText("Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren."));
    QCOMPARE(app_->session()->white().name, "Clara");
    app_->click(app_->itemWithText("Abbrechen"));
    QTRY_VERIFY(!asks());
    QCOMPARE(app_->session()->white().name, "Anna");
}

// Closed in the middle of the questions, when some games are set aside
void TestRestart::questionsDoNotLoseGames()
{
    app_->load("[White \"Clara\"]\n\n1. d4 d5 *");
    app_->session()->goToEnd();
    app_->drag("c2", "c4");
    endFriendGame("[White \"Anna\"]\n[Black \"Ben\"]\n[Date \"2026.12.25\"]\n[Time \"10:00:00\"]\n\n1. e4 e5 1-0");
    app_->load("1. a3 *");
    QTRY_VERIFY(asks());
    app_->click(app_->itemWithText("Verwerfen"));
    QCOMPARE(app_->session()->white().name, "Clara");
    restart();
    QVERIFY(!asks());
    QCOMPARE(app_->session()->white().name, "Anna");
    QVERIFY(app_->session()->isModified() && app_->session()->coversMoves());
}

// Its seat is deleted right after the end, so a crash in this moment must not lose it.
void TestRestart::endOfAGameAgainstAFriend()
{
    app_->session()->beginLive([](const core::Move &) { });
    app_->session()->showLive(core::readPgn("[White \"Anna\"]\n\n1. e4 e5 *").games.at(0), std::nullopt);
    // The running one belongs to SeatStore, and must not appear without its lock.
    QVERIFY(app_->singleton<SessionKeeper>("SessionKeeper")->store());
    QVERIFY(!stored().contains("Anna"));
    app_->session()->showLive(core::readPgn("[White \"Anna\"]\n\n1. e4 e5 2. Nf3 1-0").games.at(0), std::nullopt);
    kill();
    start();
    QCOMPARE(app_->session()->white().name, "Anna");
    QVERIFY(app_->session()->isOnlyHere());
}

void TestRestart::everyViewComesBack_data()
{
    QTest::addColumn<QString>("view");
    QTest::addColumn<QString>("expected");
    for (const char *view : {"analysis", "load", "friend", "appearance", "analysisSettings", "friendSettings"})
        QTest::newRow(view) << view << view;
}

void TestRestart::everyViewComesBack()
{
    QFETCH(QString, view);
    QFETCH(QString, expected);
    app_->loadExample();
    app_->window()->setProperty("view", view);
    restart();
    QCOMPARE(this->view(), expected);
    QCOMPARE(app_->session()->game().mainLine().size(), 34);
    QVERIFY(!app_->window()->grabWindow().isNull());
}

void TestRestart::noAnalysisStarts()
{
    app_->loadExample();
    setState(Qt::ApplicationInactive);
    kill();
    int engines = 0;
    EngineProvider provider = AppWindow::withoutEngine();
    provider.create = [&engines, create = provider.create](const QString &id) {
        ++engines;
        return create(id);
    };
    app_ = AppWindow::phone(provider);
    QVERIFY(app_->open({412, 915}));
    QCOMPARE(app_->session()->game().mainLine().size(), 34);
    QTest::qWait(20);
    QCOMPARE(engines, 0);
    QVERIFY(app_->singleton<GameAnalysis>("GameAnalysis")->state() == GameAnalysis::Idle);
}

void TestRestart::openedFileWins()
{
    app_->load("1. d4 d5 *");
    restart();
    app_->loader()->loadContent("new.pgn", QByteArray("1. e4 *"));
    app_->waitForLoader();
    QVERIFY(!asks());
    QCOMPARE(app_->session()->fileName(), "new.pgn");

    app_->session()->goToEnd();
    app_->drag("e7", "e5");
    restart();
    app_->loader()->loadContent("other.pgn", QByteArray("1. c4 *"));
    app_->waitForLoader();
    QTRY_VERIFY(asks());
    QCOMPARE(app_->session()->fileName(), "new.pgn");
    app_->click(app_->itemWithText("Verwerfen"));
    QTRY_COMPARE(app_->session()->fileName(), "other.pgn");
}

void TestRestart::damagedFiles_data()
{
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<int>("moves"); // that come back
    const auto session = [](const char *games) {
        return withChecksum(QByteArray(R"({"version":1,"view":"load","flipped":true,"games":)") + games + "}");
    };
    QTest::newRow("empty") << QByteArray() << 0;
    QTest::newRow("nonsense") << QByteArray("\x01\xff{\n\n") << 0;
    QTest::newRow("no checksum") << QByteArray(R"({"version":1,"view":"load","games":[]})") << 0;
    QTest::newRow("wrong checksum") << QByteArray(64, 'a') + '\n' + R"({"version":1,"view":"load","games":[]})" << 0;
    QTest::newRow("no JSON") << withChecksum("games") << 0;
    QTest::newRow("another version") << withChecksum(R"({"version":2,"view":"load","games":[]})") << 0;
    QTest::newRow("no version") << withChecksum(R"({"view":"load","games":[]})") << 0;
    QTest::newRow("no PGN") << session(R"([{"pgn":"","position":[]}])") << 0;
    QTest::newRow("wrong types") << session(R"([1,[],null])") << 0;
    QTest::newRow("illegal move") << session(R"([{"pgn":"1. e5 *"}])") << 0;
    QTest::newRow("two games in one") << session(R"([{"pgn":"1. e4 *\n\n1. d4 *"}])") << 0;
    QTest::newRow("position that does not exist") << session(R"([{"pgn":"1. e4 *","position":["d2d4"]}])") << 1;
    QTest::newRow("way of wrong types") << session(R"([{"pgn":"1. e4 *","position":[4]}])") << 1;
    QTest::newRow("too many games") << session("[" + QByteArray(R"({"pgn":"1. e4 *"},)").repeated(200) + R"({"pgn":"1. e4 *"}])") << 1;
    QTest::newRow("huge") << withChecksum(QByteArray(17 * 1024 * 1024, ' ')) << 0;
}

void TestRestart::damagedFiles()
{
    QFETCH(QByteArray, content);
    QFETCH(int, moves);
    kill();
    write(content);
    start();
    QCOMPARE(app_->session()->game().mainLine().size(), std::size_t(moves + 1));
    QVERIFY(!app_->session()->isModified());
    QCOMPARE(view(), moves > 0 ? "load" : "analysis");
    // Only the place in the game was wrong.
    const bool isWhole = moves > 0 && content.size() < 1000;
    const QByteArrayList kept = isWhole ? QByteArrayList() : QByteArrayList{content};
    QVERIFY(aside() == kept);
    QCOMPARE(notice().isEmpty(), isWhole);
    // The next one takes its place, but whatever was in the damaged one stays.
    app_->loadExample();
    restart();
    QCOMPARE(app_->session()->game().mainLine().size(), 34);
    QVERIFY(aside() == kept);

    // Cut off at any point
    const QByteArray whole = stored();
    kill();
    for (qsizetype size = 0; size < whole.size(); size += std::max<qsizetype>(1, whole.size() / 7)) {
        write(whole.first(size));
        const RestoredSession restored = SessionStore(folder()).load();
        QVERIFY(!restored.isWhole && restored.session.games.empty());
    }
    write(whole);
    QVERIFY(SessionStore(folder()).load().isWhole);
}

void TestRestart::crashesDoNotRepeatForever()
{
    app_->drag("e2", "e4");
    setState(Qt::ApplicationInactive);
    const QByteArray lost = stored();
    // The app never lives long enough to tell that the start has succeeded.
    for (int i = 0; i < 2; ++i) {
        kill();
        start();
        QCOMPARE(app_->board(), kAfterE4);
        QCOMPARE(notice(), "");
    }
    kill();
    start();
    QCOMPARE(app_->session()->game().mainLine().size(), 1);
    QCOMPARE(view(), "analysis");
    QVERIFY(aside() == QByteArrayList{lost}); // The only copy of these moves
    // The next starts do not try the same again, and new games are kept as usual.
    app_->load("1. d4 d5 2. c4 *");
    restart();
    QCOMPARE(app_->session()->game().mainLine().size(), 4);
    // The user can open the moves, also later.
    app_->window()->setProperty("view", "analysis");
    QVERIFY(notice().startsWith("Deine letzten Partien ließen sich nicht ganz wiederherstellen."));
    QTRY_VERIFY(app_->itemWithText(notice()));
    app_->click(app_->itemWithText("Partien öffnen"));
    app_->waitForLoader();
    app_->session()->goToEnd();
    QCOMPARE(app_->board(), kAfterE4);
    app_->window()->setProperty("view", "analysis");
    app_->click(app_->itemWithText("Meldung schließen"));
    QCOMPARE(notice(), "");
    restart();
    QCOMPARE(notice(), "");
    QVERIFY(aside() == QByteArrayList{lost});
}

void TestRestart::oneBadGameLosesNoOther()
{
    kill();
    const QByteArray before = withChecksum(R"({"version":1,"view":"analysis","flipped":false,"games":[{"pgn":"1. e4 *","unsaved":true},{"pgn":"1. e5 *","unsaved":true},{"pgn":"1. d4 d5 *","unsaved":true}]})");
    write(before);
    start();
    QVERIFY(app_->session()->isModified() && app_->session()->coversMoves());
    QCOMPARE(app_->session()->game().mainLine().size(), 2);
    QVERIFY(aside() == QByteArrayList{before});
    QVERIFY(!notice().isEmpty());
    // Closed at once, the good ones are still there, and nothing is put aside twice.
    kill();
    start();
    QVERIFY(app_->session()->isModified() && app_->session()->coversMoves());
    QVERIFY(aside() == QByteArrayList{before});
}

// A folder in place of the number of failed starts
void TestRestart::unwritableCounter()
{
    app_->drag("e2", "e4");
    setState(Qt::ApplicationInactive);
    kill();
    QVERIFY(QDir().mkpath(folder() + "/last-session.starts/x"));
    for (int i = 0; i < 4; ++i) {
        start();
        QVERIFY(app_->session()->isModified());
        setState(Qt::ApplicationInactive);
        kill();
    }
    QCOMPARE(namesAside(), QStringList());
}

void TestRestart::fullDiskAtTheStart()
{
#ifdef Q_OS_LINUX
    app_->drag("e2", "e4");
    setState(Qt::ApplicationInactive);
    kill();
    const QByteArray before = stored();
    // No file can grow, as on a full disk.
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit usual{};
    getrlimit(RLIMIT_FSIZE, &usual);
    rlimit none = usual;
    none.rlim_cur = 0;
    setrlimit(RLIMIT_FSIZE, &none);
    const auto restore = qScopeGuard([&usual] { setrlimit(RLIMIT_FSIZE, &usual); });
    start();
    QVERIFY(app_->session()->isModified());
    app_->drag("e7", "e5");
    QVERIFY(!app_->singleton<SessionKeeper>("SessionKeeper")->store());
    QVERIFY(stored() == before);
    setrlimit(RLIMIT_FSIZE, &usual);
    restart();
    QCOMPARE(app_->session()->currentNode(), 2);
    QVERIFY(app_->session()->isModified());
#else
    QSKIP("Needs a limit for the size of files");
#endif
}

void TestRestart::nothingIsStoredBeforeTheOldFileIsSafe()
{
#ifdef Q_OS_UNIX
    kill();
    const QByteArray before = withChecksum(R"({"version":2,"games":[{"pgn":"1. e4 *","unsaved":true}]})");
    write(before);
    // Files in it can neither be renamed nor replaced.
    QVERIFY(QFile::setPermissions(folder(), QFile::ReadOwner | QFile::ExeOwner));
    const auto restore = qScopeGuard([] { QFile::setPermissions(folder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
    if (QFileInfo(folder()).isWritable())
        QSKIP("An administrator may write everywhere.");
    start();
    QVERIFY(!notice().isEmpty());
    app_->drag("d2", "d4");
    QVERIFY(!app_->singleton<SessionKeeper>("SessionKeeper")->store());
    app_->window()->close();
    QTRY_VERIFY(app_->itemWithText("Vor dem Beenden speichern?"));
    app_->click(app_->itemWithText("Abbrechen"));
    QTRY_VERIFY(!asks());
    QVERIFY(stored() == before);
    // As soon as it is possible, both are kept.
    QFile::setPermissions(folder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    restart();
    QVERIFY(aside() == QByteArrayList{before});
    QVERIFY(app_->session()->isModified());
#else
    QSKIP("Needs the rights of folders");
#endif
}

void TestRestart::filesAsideAreLimited()
{
    kill();
    const SessionStore store(folder());
    const auto putAside = [&](const QByteArray &content) {
        write(content);
        return store.putAside();
    };
    const auto session = [](const char *pgn, bool unsaved) {
        return withChecksum(QByteArray(R"({"version":1,"view":"load","flipped":true,"games":[{"pgn":")") + pgn + R"(","unsaved":)"
                            + (unsaved ? "true" : "false") + "}]}");
    };
    const QByteArrayList precious{session("1. e4 *", true), "damaged", session("1. d4 *", true).chopped(3),
                                  withChecksum(R"({"version":9,"games":[]})")};
    for (const QByteArray &content : precious)
        QVERIFY(!putAside(content).isEmpty());
    for (int i = 1; i <= 12; ++i)
        QVERIFY(!putAside(session(qPrintable(QStringLiteral("%1. h3 *").arg(i)), false)).isEmpty());
    // Every one that may contain something unsaved stays, of the others only the last ones.
    for (const QByteArray &content : precious)
        QVERIFY(aside().contains(content));
    QCOMPARE(aside().size(), precious.size() + 6);
    QVERIFY(aside().contains(session("12. h3 *", false)) && !aside().contains(session("6. h3 *", false)));
    // The same content once is enough, and its name is a new one.
    const QStringList names = namesAside();
    const QString name = putAside(precious[0]);
    QVERIFY(!names.contains(name));
    QCOMPARE(aside().count(precious[0]), 1);
}

// The user goes back to another app at once.
void TestRestart::quickStartsAreNoCrashes()
{
    app_->loadExample();
    for (int i = 0; i < 5; ++i)
        restart();
    QCOMPARE(app_->session()->game().mainLine().size(), 34);
}

void TestRestart::onlyTheAppCanRead()
{
    app_->loadExample();
    setState(Qt::ApplicationInactive);
    QVERIFY(QFile::exists(file()));
#ifdef Q_OS_UNIX
    const auto others = QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther;
    QCOMPARE(QFile::permissions(file()) & others, QFile::Permissions());
#endif
}

void TestRestart::quittingNeedsNoQuestion()
{
    app_->drag("e2", "e4");
    QVERIFY(app_->session()->isModified());
    app_->window()->close();
    QVERIFY(!app_->window()->isVisible());
    kill();
    start();
    QCOMPARE(app_->session()->currentNode(), 1);
    QVERIFY(app_->session()->isModified());
}

void TestRestart::quittingAsksIfStoringFails()
{
    app_->drag("e2", "e4");
    // A file in place of the folder, because the rights of folders do not stop an administrator.
    QDir(folder()).removeRecursively();
    QFile obstacle(folder());
    QVERIFY(obstacle.open(QIODevice::WriteOnly));
    app_->window()->close();
    QVERIFY(app_->window()->isVisible());
    QTRY_VERIFY(app_->itemWithText("Vor dem Beenden speichern?"));
    app_->click(app_->itemWithText("Abbrechen"));
    QTRY_VERIFY(!asks());
    QVERIFY(obstacle.remove());
    app_->window()->close();
    QVERIFY(!app_->window()->isVisible());
}

// After a restart of the phone, the number of the process may belong to another app. Nobody could ever unlock it.
void TestRestart::oldMarksDoNotLockAPhone()
{
    kill();
    // Left behind: nobody has the file open any more, but it names a process that is there, this one.
    const QDir marks(RunningGame::defaultFolder());
    RunningGame running;
    QVERIFY(running.setRunning(true));
    const QStringList names = marks.entryList({"*.lock"}, QDir::Files);
    QCOMPARE(names.size(), 1);
    QVERIFY(QFile::copy(marks.filePath(names.constFirst()), marks.filePath("old.lock")));
    running.setRunning(false);
    QCOMPARE(marks.entryList({"*.lock"}, QDir::Files), QStringList{"old.lock"});
    QVERIFY(RunningGame::exists());
    start();
    QVERIFY(!app_->singleton<GameAnalysis>("GameAnalysis")->isLocked());
}

void TestRestart::desktopStartsEmpty()
{
    app_->loadExample();
    setState(Qt::ApplicationInactive);
    const QByteArray before = stored();
    kill();
    app_ = std::make_unique<AppWindow>();
    QVERIFY(app_->open());
    QCOMPARE(app_->session()->game().mainLine().size(), 1);
    app_->drag("e2", "e4");
    setState(Qt::ApplicationInactive);
    QCOMPARE(stored(), before);
    app_->window()->close();
    QTRY_VERIFY(app_->itemWithText("Vor dem Beenden speichern?"));
    app_->click(app_->itemWithText("Abbrechen"));
    QTRY_VERIFY(!asks());
}

void TestRestart::lostGamesAreUnsaved_data()
{
    QTest::addColumn<QByteArray>("games");
    QTest::newRow("one") << QByteArray(R"([{"pgn":"1. e4 e5 2. Nf3 *","unsaved":true}])");
    QTest::newRow("several") << QByteArray(R"([{"pgn":"1. e4 e5 2. Nf3 *","unsaved":true},{"pgn":"1. c4 *","unsaved":true}])");
}

// Otherwise the next game would replace them without a question.
void TestRestart::lostGamesAreUnsaved()
{
    QFETCH(QByteArray, games);
    kill();
    write(withChecksum(R"({"version":2,"view":"analysis","games":)" + games + "}"));
    start();
    QTRY_VERIFY(app_->itemWithText("Partien öffnen"));
    app_->click(app_->itemWithText("Partien öffnen"));
    app_->waitForLoader();
    if (games.contains("c4")) {
        QCOMPARE(app_->loader()->choices()->rowCount(), 2);
        app_->loader()->choose(0);
    }
    QCOMPARE(app_->session()->game().mainLine().size(), 4);
    QVERIFY(app_->session()->isModified());
    app_->load("1. d4 *");
    QTRY_VERIFY(asks());
    app_->click(app_->itemWithText("Verwerfen"));
    QTRY_COMPARE(app_->session()->game().mainLine().size(), 2);
    // Only the lost ones are special.
    QVERIFY(!app_->session()->isModified());
    app_->load("1. d4 *\n\n1. a3 *");
    app_->loader()->choose(0);
    QVERIFY(!app_->session()->isModified());
}

// The app may end right after the file was put aside, before it could store anything else.
void TestRestart::noticeDependsOnTheFiles()
{
    kill();
    const SessionStore store(folder());
    const auto putAside = [&store, this](const char *pgn) {
        write(withChecksum(QByteArray(R"({"version":2,"games":[{"pgn":")") + pgn + R"(","unsaved":true}]})"));
        QVERIFY(!store.putAside().isEmpty());
    };
    putAside("1. e4 *");
    start();
    QVERIFY(!notice().isEmpty());
    kill();
    putAside("1. d4 *");
    start();
    // The second one does not hide the first one.
    auto *keeper = app_->singleton<SessionKeeper>("SessionKeeper");
    QVERIFY(keeper->lostGames().contains("e4") && keeper->lostGames().contains("d4"));
    keeper->dismissNotice();
    QCOMPARE(notice(), "");
    restart();
    QCOMPARE(notice(), "");
    kill();
    putAside("1. c4 *");
    start();
    keeper = app_->singleton<SessionKeeper>("SessionKeeper");
    QVERIFY(!notice().isEmpty());
    QCOMPARE(keeper->lostGames(), "1. c4 *");
}

void TestRestart::noticeWithoutAFileAside()
{
#ifdef Q_OS_UNIX
    kill();
    const QByteArray before = withChecksum(R"({"version":2,"games":[{"pgn":"1. e4 *","unsaved":true}]})");
    write(before);
    QVERIFY(QFile::setPermissions(folder(), QFile::ReadOwner | QFile::ExeOwner));
    const auto restore = qScopeGuard([] { QFile::setPermissions(folder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
    if (QFileInfo(folder()).isWritable())
        QSKIP("An administrator may write everywhere.");
    start();
    QTRY_VERIFY(app_->itemWithText("Meldung schließen"));
    app_->click(app_->itemWithText("Meldung schließen"));
    QCOMPARE(notice(), "");
    // Only the message is gone, not the protection.
    QVERIFY(!app_->singleton<SessionKeeper>("SessionKeeper")->store());
    QVERIFY(stored() == before);
    kill();
    start();
    QVERIFY(!notice().isEmpty());
#else
    QSKIP("Needs the rights of folders");
#endif
}

namespace {

const auto kOpenLost = QStringLiteral("Aufgehobene Partien öffnen");
const auto kDeleteLost = QStringLiteral("Aufgehobene Partien löschen …");
const auto kNoGameFound = QStringLiteral("Darin wurde keine Partie gefunden, wahrscheinlich ist die Datei beschädigt. Du kannst sie löschen.");

} // namespace

void TestRestart::lostGamesCanBeOpenedLater()
{
    app_->window()->setProperty("view", "load");
    QVERIFY(!app_->itemWithText(kOpenLost) && !app_->itemWithText(kDeleteLost));

    startWithLost(R"([{"pgn":"1. e4 e5 2. Nf3 *","unsaved":true}])");
    press(kOpenLost);
    app_->waitForLoader();
    QCOMPARE(app_->session()->game().mainLine().size(), 4);
    QVERIFY(app_->session()->isModified());
    QCOMPARE(view(), "analysis");

    // Several, from two files, and one of them cannot be read
    startWithLost(R"([{"pgn":"1. c4 *","unsaved":true},{"pgn":"1. e5 *","unsaved":true}])");
    press(kOpenLost);
    app_->waitForLoader();
    QCOMPARE(app_->loader()->choices()->rowCount(), 2);
    app_->loader()->choose(1);
    QCOMPARE(app_->session()->game().mainLine().size(), 2);
    QCOMPARE(namesAside().size(), 2);
}

void TestRestart::lostGamesCanBeDeleted()
{
    startWithLost(R"([{"pgn":"1. e4 *","unsaved":true}])");
    const QByteArrayList before = aside();
    QCOMPARE(before.size(), 1);
    // The first answer keeps them, and so does going back.
    press(kDeleteLost);
    QTRY_VERIFY(app_->itemWithText("Behalten") && app_->itemWithText("Behalten")->hasActiveFocus());
    app_->click(app_->itemWithText("Behalten"));
    QTRY_VERIFY(!app_->itemWithText("Behalten"));
    press(kDeleteLost);
    QTRY_VERIFY(app_->itemWithText("Behalten"));
    QCOMPARE(app_->window()->property("topLayer").toString(), "lostQuestion");
    QMetaObject::invokeMethod(app_->window(), "goBack");
    QTRY_VERIFY(!app_->itemWithText("Behalten"));
    QCOMPARE(view(), "load");
    QVERIFY(aside() == before);

    press(kDeleteLost);
    QTRY_VERIFY(app_->itemWithText("Endgültig löschen"));
    // Another one that is put aside meanwhile is not part of the question.
    const QByteArray later = withChecksum(R"({"version":2,"games":[{"pgn":"1. d4 *","unsaved":true}]})");
    write(later);
    QVERIFY(!SessionStore(folder()).putAside().isEmpty());
    app_->click(app_->itemWithText("Endgültig löschen"));
    QTRY_VERIFY(aside() == QByteArrayList{later});
    press(kDeleteLost);
    QTRY_VERIFY(app_->itemWithText("Endgültig löschen"));
    app_->click(app_->itemWithText("Endgültig löschen"));
    QTRY_COMPARE(namesAside(), QStringList());
    QTRY_VERIFY(!app_->itemWithText(kOpenLost) && !app_->itemWithText(kDeleteLost));
}

// The second tap can hit an answer that nobody has read yet.
void TestRestart::doubleTapDeletesNothing()
{
    startWithLost(R"([{"pgn":"1. e4 *","unsaved":true}])");
    QTRY_COMPARE(app_->window()->property("contentItem").value<QQuickItem *>()->opacity(), 1);
    QStyleHints *hints = QGuiApplication::styleHints();
    const auto restore = qScopeGuard([hints, usual = hints->mouseDoubleClickInterval()] { hints->setMouseDoubleClickInterval(usual); });
    hints->setMouseDoubleClickInterval(1500);
    QPointingDevice *finger = QTest::createTouchDevice();
    for (const bool touches : {false, true}) {
        press(kDeleteLost);
        QQuickItem *answer = app_->itemWithText("Endgültig löschen");
        QVERIFY(answer);
        app_->window()->grabWindow();
        const QPoint place = AppWindow::center(answer);
        if (touches) {
            QTest::touchEvent(app_->window(), finger).press(0, place);
            QTest::touchEvent(app_->window(), finger).release(0, place);
        } else {
            QTest::mouseClick(app_->window(), Qt::LeftButton, {}, place);
        }
        QVERIFY(app_->itemWithText("Endgültig löschen"));
        QCOMPARE(namesAside().size(), 1);
        // A key that is still held from before is no answer either, a new one is.
        const auto key = [this](QEvent::Type type, bool repeats) {
            QKeyEvent event(type, Qt::Key_Space, {}, " ", repeats);
            QCoreApplication::sendEvent(app_->window(), &event);
        };
        key(QEvent::KeyPress, true);
        key(QEvent::KeyRelease, false);
        QVERIFY(app_->itemWithText("Behalten"));
        key(QEvent::KeyPress, false);
        key(QEvent::KeyRelease, false);
        QTRY_VERIFY(!app_->itemWithText("Behalten"));
    }
    hints->setMouseDoubleClickInterval(20);
    press(kDeleteLost);
    app_->click(app_->itemWithText("Endgültig löschen"));
    QTRY_COMPARE(namesAside(), QStringList());
}

void TestRestart::failedDeletionIsTold()
{
#ifdef Q_OS_UNIX
    startWithLost(R"([{"pgn":"1. e4 *","unsaved":true}])");
    const QByteArrayList before = aside();
    QVERIFY(QFile::setPermissions(folder(), QFile::ReadOwner | QFile::ExeOwner));
    const auto restore = qScopeGuard([] { QFile::setPermissions(folder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
    if (QFileInfo(folder()).isWritable())
        QSKIP("An administrator may write everywhere.");
    press(kDeleteLost);
    app_->click(app_->itemWithText("Endgültig löschen"));
    QTRY_VERIFY(app_->itemWithText("Die aufgehobenen Partien ließen sich nicht alle löschen. Versuche es später noch einmal."));
    QVERIFY(aside() == before);
    QVERIFY(app_->itemWithText(kOpenLost) && app_->itemWithText(kDeleteLost));
    // The user knows about this file already.
    QCOMPARE(notice(), "");
    QFile::setPermissions(folder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    restart();
    QCOMPARE(notice(), "");
#else
    QSKIP("Needs the rights of folders");
#endif
}

// After everything was deleted, the first name is used again.
void TestRestart::newNamesAreAnnouncedAgain()
{
    startWithLost(R"([{"pgn":"1. e4 *","unsaved":true}])");
    const QStringList names = namesAside();
    QVERIFY(app_->singleton<SessionKeeper>("SessionKeeper")->deleteAside(names));
    kill();
    write(withChecksum(R"({"version":2,"games":[{"pgn":"1. d4 *","unsaved":true}]})"));
    start();
    QCOMPARE(namesAside(), names);
    QVERIFY(!notice().isEmpty());
}

// The same content once more: putAside() has removed the first file itself.
void TestRestart::namesThatAreGoneAreForgotten()
{
    const auto lose = [this](const char *pgn) {
        kill();
        write(withChecksum(QByteArray(R"({"version":2,"games":[{"pgn":")") + pgn + R"(","unsaved":true}]})"));
        start();
        QVERIFY(!notice().isEmpty());
    };
    lose("1. e4 *");
    const QStringList first = namesAside();
    app_->singleton<SessionKeeper>("SessionKeeper")->dismissNotice();
    lose("1. e4 *");
    QVERIFY(namesAside().size() == 1 && namesAside() != first);
    QVERIFY(app_->singleton<SessionKeeper>("SessionKeeper")->deleteAside(namesAside()));
    lose("1. d4 *");
    QCOMPARE(namesAside(), first);
}

void TestRestart::filesThatCannotBeReadNow()
{
#ifdef Q_OS_UNIX
    startWithLost(R"([{"pgn":"1. e4 *","unsaved":true}])");
    const QString path = folder() + '/' + namesAside().constFirst();
    QVERIFY(QFile::setPermissions(path, {}));
    if (QFile(path).open(QIODevice::ReadOnly))
        QSKIP("An administrator may read everything.");
    app_->window()->setProperty("view", "analysis");
    app_->window()->setProperty("view", "load");
    QTRY_VERIFY(app_->itemWithText("Sie lassen sich gerade nicht lesen. Versuche es später noch einmal."));
    QVERIFY(!app_->itemWithText(kNoGameFound) && !app_->itemWithText(kOpenLost) && !app_->itemWithText(kDeleteLost));
    // The message does not call it damaged either.
    QSettings().remove("session/dismissed");
    restart();
    QVERIFY(!notice().isEmpty() && !notice().contains("beschädigt"));
    // Later, everything is there.
    QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));
    app_->window()->setProperty("view", "analysis");
    app_->window()->setProperty("view", "load");
    QTRY_VERIFY(app_->itemWithText(kOpenLost) && app_->itemWithText(kDeleteLost));
#else
    QSKIP("Needs the rights of files");
#endif
}

void TestRestart::nothingUnreadIsTakenForACopy()
{
#ifdef Q_OS_UNIX
    kill();
    const SessionStore store(folder());
    for (const char *content : {"one", "another"}) {
        write(content);
        QVERIFY(QFile::setPermissions(file(), {}));
        if (QFile(file()).open(QIODevice::ReadOnly))
            QSKIP("An administrator may read everything.");
        QVERIFY(!store.putAside().isEmpty());
    }
    QCOMPARE(namesAside().size(), 2);
#else
    QSKIP("Needs the rights of files");
#endif
}

void TestRestart::unreadableFilesCanOnlyBeDeleted()
{
    for (const char *games : {"[]", R"([{"pgn":"1. e5 *"}])"}) {
        startWithLost(games);
        QTRY_VERIFY(app_->itemWithText(kDeleteLost));
        QVERIFY(!app_->itemWithText(kOpenLost));
        QVERIFY(app_->itemWithText(kNoGameFound));
    }
}

// Rule T5
void TestRestart::lostGamesAreLockedDuringAGame()
{
    startWithLost(R"([{"pgn":"1. e4 *","unsaved":true}])");
    press(kDeleteLost);
    QTRY_VERIFY(app_->itemWithText("Behalten"));
    app_->singleton<GameAnalysis>("GameAnalysis")->setLocked(true);
    QTRY_VERIFY(!app_->itemWithText("Behalten"));
    QVERIFY(view() != "load");
    QVERIFY(!app_->itemWithText(kOpenLost) && !app_->itemWithText(kDeleteLost));
    app_->loader()->loadUnsaved("1. e4 *");
    QCOMPARE(app_->session()->game().mainLine().size(), 1);
    QCOMPARE(namesAside().size(), 1);
}

void TestRestart::entryForLostGamesFits_data()
{
    QTest::addColumn<QByteArray>("games");
    QTest::newRow("readable") << QByteArray(R"([{"pgn":"1. e4 *","unsaved":true}])");
    QTest::newRow("damaged") << QByteArray("[]");
}

// Rules L4, L6 and B3
void TestRestart::entryForLostGamesFits()
{
    QFETCH(QByteArray, games);
    startWithLost(games);
    // Until then, the window is empty.
    QTRY_COMPARE(app_->window()->property("contentItem").value<QQuickItem *>()->opacity(), 1);
    const QFont font = QGuiApplication::font();
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    const auto check = [this](QQuickItem *root, const QByteArray &where) {
        QList<QQuickItem *> open{root};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeLast();
            if (!item->isVisible())
                continue;
            open += item->childItems();
            const QRectF area = AppWindow::area(item);
            if (item->inherits("QQuickAbstractButton"))
                QVERIFY2(item->width() >= 44 && item->height() >= 44, where);
            if (!item->inherits("QQuickText"))
                continue;
            QVERIFY2(area.left() >= 0 && area.right() <= app_->window()->width(), where + describeWidth(item));
            QVERIFY2(item->property("contentWidth").toDouble() <= item->width() + 1, where + describeWidth(item));
            QVERIFY2(item->property("contentHeight").toDouble() <= item->height() + 1, where + describeWidth(item));
        }
    };
    for (const bool wide : {false, true}) {
        QGuiApplication::setFont(wide ? wideFont() : font);
        for (const int textSize : {100, 200}) {
            app_->appearance()->setTextSize(textSize);
            for (const QSize size : {QSize(360, 800), QSize(375, 812), QSize(440, 956), QSize(812, 375)}) {
                app_->resize(size);
                const QByteArray where = QStringLiteral("%1x%2, %3 %%4: ").arg(size.width()).arg(size.height()).arg(textSize)
                                             .arg(wide ? ", wide" : "").toUtf8();
                app_->itemWithText(kDeleteLost)->setFocus(false);
                app_->itemWithText(kDeleteLost)->forceActiveFocus(Qt::TabFocusReason);
                app_->window()->grabWindow();
                QVERIFY2(QRectF(QPointF(0, 0), QSizeF(size)).contains(AppWindow::area(app_->itemWithText(kDeleteLost))), where);
                check(app_->item("LostGames"), where);
                press(kDeleteLost);
                QTRY_VERIFY(app_->itemWithText("Behalten"));
                app_->window()->grabWindow();
                check(app_->item("QQuickPopupItem"), where);
                QMetaObject::invokeMethod(app_->window(), "goBack");
                QTRY_VERIFY(!app_->itemWithText("Behalten"));
            }
        }
    }
    app_->appearance()->setTextSize(100);
}

int main(int argc, char **argv)
{
    return runAppTest<TestRestart>(argc, argv);
}
#include "tst_restart.moc"
