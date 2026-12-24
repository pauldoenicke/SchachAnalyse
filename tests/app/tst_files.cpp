// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "dropped.h"
#include "fake_chesscom.h"

#include "analysis/game_analysis.h"
#include "game/running_game.h"
#include "load/game_saver.h"
#include "load/recent_games.h"

#include <QClipboard>
#include <QFile>
#include <QFileOpenEvent>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>

#include <functional>

using Way = std::function<void(AppWindow &, const QUrl &)>;
Q_DECLARE_METATYPE(Way)

namespace {

// Every way in which a file gets into the app, apart from the dialog, which belongs to the system
void addWays()
{
    QTest::addColumn<Way>("open");
    QTest::newRow("argument") << Way([](AppWindow &app, const QUrl &file) { app.openArguments({"app", file.toLocalFile()}); });
    QTest::newRow("event of macOS") << Way([](AppWindow &, const QUrl &file) {
        QFileOpenEvent event(file);
        QCoreApplication::sendEvent(QCoreApplication::instance(), &event);
    });
    QTest::newRow("drag and drop") << Way([](AppWindow &app, const QUrl &file) {
        Dropped dropped(app.window(), {file});
        dropped.enter();
        dropped.drop();
    });
    QTest::newRow("opened last") << Way([](AppWindow &app, const QUrl &file) {
        QSettings settings;
        settings.beginWriteArray("load/recentGames", 1);
        settings.setArrayIndex(0);
        settings.setValue("address", file);
        settings.endArray();
        auto *recent = app.singleton<RecentGames>("RecentGames");
        recent->refresh();
        recent->open(0);
    });
}

} // namespace

class TestFiles : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void everyWayOpensAFile_data() { addWays(); }
    void everyWayOpensAFile();
    void everyWayAsksBeforeMovesAreLost_data() { addWays(); }
    void everyWayAsksBeforeMovesAreLost();
    void nothingLoadsDuringAGame_data() { addWays(); }
    void nothingLoadsDuringAGame();
    void nothingLoadsWhileAnotherWindowPlays_data() { addWays(); }
    void nothingLoadsWhileAnotherWindowPlays();
    void lockEndsWhatIsOnItsWay();
    void relativeArgument();
    void programOpensItsArgument();

    void suitableThingsCanBeDropped_data();
    void suitableThingsCanBeDropped();
    void otherThingsAreRefused_data();
    void otherThingsAreRefused();
    void openQuestionRefusesDrops();
    void problemsOfFilesAreShown_data();
    void problemsOfFilesAreShown();

    void savesIntoItsOwnFile();
    void savesOtherFilesOnlyUnderAnotherName_data();
    void savesOtherFilesOnlyUnderAnotherName();
    void failedSavingIsShown();
    void questionSavesIntoTheFile();

    void listSurvivesARestart();
    void listIsLimitedAndClearable();
    void missingFileIsExplained();
    void otherWindowsShareTheList();
    void onlineGamesCanBeOpenedAgain();

private:
    QUrl file(const QString &name, const QByteArray &content)
    {
        QFile file(folder_->filePath(name));
        if (file.open(QIODevice::WriteOnly))
            file.write(content);
        return QUrl::fromLocalFile(file.fileName());
    }
    static QByteArray contentOf(const QUrl &url)
    {
        QFile file(url.toLocalFile());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    RecentGames *recent() { return app_->singleton<RecentGames>("RecentGames"); }
    qsizetype moveCount() { return static_cast<qsizetype>(app_->session()->game().mainLine().size()) - 1; }
    bool shows(const QString &text)
    {
        app_->window()->grabWindow();
        return app_->itemWithText(text) != nullptr;
    }
    QString refusal() { return "Während einer Partie gegen einen Freund lässt sich keine andere Partie laden. Spiele sie zuerst zu Ende."; }

    std::unique_ptr<QTemporaryDir> folder_;
    std::unique_ptr<AppWindow> app_;
};

void TestFiles::init()
{
    QSettings().clear();
    folder_ = std::make_unique<QTemporaryDir>();
    app_ = std::make_unique<AppWindow>();
    QVERIFY(app_->open());
}

void TestFiles::cleanup()
{
    QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
    app_.reset();
}

void TestFiles::everyWayOpensAFile()
{
    QFETCH(Way, open);
    QDir(folder_->path()).mkdir("Müller & Söhne");
    for (const QString name : {"a.pgn", "Müller & Söhne/Große Partie 100% #1.pgn"}) {
        const QUrl url = file(name, "[White \"Zoë\"]\n\n1. e4 e5 2. Nf3 *");
        app_->startOver();
        open(*app_, url);
        app_->waitForLoader();
        QCOMPARE(app_->loader()->error(), "");
        QCOMPARE(app_->session()->white().name, "Zoë");
        QCOMPARE(app_->window()->property("view").toString(), "analysis");
        QCOMPARE(app_->session()->file(), url);
        QCOMPARE(app_->window()->title(), QFileInfo(name).fileName() + " – SchachAnalyse");
        QVERIFY(recent()->names().constFirst().startsWith(QFileInfo(name).fileName()));
    }
}

void TestFiles::everyWayAsksBeforeMovesAreLost()
{
    QFETCH(Way, open);
    const QUrl url = file("a.pgn", "1. d4 d5 *");
    app_->drag("e2", "e4");
    for (const char *answer : {"Abbrechen", "Verwerfen"}) {
        open(*app_, url);
        app_->waitForLoader();
        QTRY_VERIFY(app_->itemWithText("Verwerfen"));
        QCOMPARE(app_->board(), "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR");
        app_->click(app_->itemWithText(answer));
        QTRY_VERIFY(!app_->itemWithText("Verwerfen"));
    }
    QCOMPARE(moveCount(), 2);
    QCOMPARE(app_->session()->file(), url);
}

void TestFiles::nothingLoadsDuringAGame()
{
    QFETCH(Way, open);
    const QUrl url = file("a.pgn", "1. d4 d5 *");
    app_->load("1. e4 *");
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    analysis->setLocked(true);
    open(*app_, url);
    app_->waitForLoader();
    QCOMPARE(moveCount(), 1);
    QCOMPARE(app_->window()->property("view").toString(), "analysis");

    // All others as well
    app_->loader()->loadExample();
    app_->loader()->loadText("1. c4 c5 2. g3 *");
    QGuiApplication::clipboard()->setText("1. c4 c5 2. g3 *");
    app_->loader()->loadClipboard();
    app_->waitForLoader();
    QVERIFY(shows(refusal()));
    for (const auto [key, modifiers] : {std::pair(Qt::Key_N, Qt::ControlModifier), std::pair(Qt::Key_V, Qt::ControlModifier),
                                        std::pair(Qt::Key_B, Qt::ControlModifier), std::pair(Qt::Key_O, Qt::ControlModifier)})
        QTest::keyClick(app_->window(), key, modifiers);
    app_->waitForLoader();
    QCOMPARE(moveCount(), 1);
    QCOMPARE(QGuiApplication::topLevelWindows().size(), 1); // no dialog

    analysis->setLocked(false);
    open(*app_, url);
    app_->waitForLoader();
    QCOMPARE(moveCount(), 2);
}

void TestFiles::nothingLoadsWhileAnotherWindowPlays()
{
    QFETCH(Way, open);
    const QUrl url = file("a.pgn", "1. d4 d5 *");
    RunningGame other;
    other.setRunning(true);
    open(*app_, url);
    app_->waitForLoader();
    QCOMPARE(moveCount(), 0);
    QVERIFY(shows(refusal()));
    other.setRunning(false);
    open(*app_, url);
    app_->waitForLoader();
    QCOMPARE(moveCount(), 2);
}

void TestFiles::lockEndsWhatIsOnItsWay()
{
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    app_->loader()->loadText("1. e4 *");
    analysis->setLocked(true);
    app_->waitForLoader();
    QCoreApplication::processEvents();
    QCOMPARE(moveCount(), 0);
    analysis->setLocked(false);

    app_->load("1. e4 *\n\n1. d4 *");
    analysis->setLocked(true);
    QCOMPARE(app_->loader()->choices()->count(), 0);
    analysis->setLocked(false);

    app_->drag("e2", "e4");
    app_->load("1. d4 *");
    QTRY_VERIFY(app_->itemWithText("Verwerfen"));
    analysis->setLocked(true);
    QVERIFY(!app_->session()->isReplacementPending());
    QTRY_VERIFY(!app_->itemWithText("Verwerfen"));
    analysis->setLocked(false);
}

void TestFiles::relativeArgument()
{
    file("a.pgn", "1. d4 d5 *");
    const QString before = QDir::currentPath();
    const auto restore = qScopeGuard([&before] { QDir::setCurrent(before); });
    QVERIFY(QDir::setCurrent(folder_->path()));
    app_->openArguments({"app", "a.pgn"});
    app_->waitForLoader();
    QCOMPARE(moveCount(), 2);
    app_->openArguments({"app"});
    app_->openArguments({"app", "--version"});
    app_->waitForLoader();
    QCOMPARE(moveCount(), 2);
}

// The real program, as the system starts it after a double click
void TestFiles::programOpensItsArgument()
{
    const QUrl url = file("Müllers Partie.pgn", "1. d4 d5 *");
    QProcess program;
    program.setProcessChannelMode(QProcess::ForwardedChannels);
    program.start(QStringLiteral(APP_PROGRAM), {url.toLocalFile()});
    QVERIFY(program.waitForStarted());
    const auto stop = qScopeGuard([&program] {
        program.kill();
        program.waitForFinished();
    });
    // It shares the settings with this test, like every other window.
    const auto listed = [this] {
        recent()->refresh();
        return !recent()->names().isEmpty();
    };
    QVERIFY(AppWindow::waitUntil(listed));
    QVERIFY(recent()->names().constFirst().startsWith("Müllers Partie.pgn"));
}

void TestFiles::suitableThingsCanBeDropped_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<QString>("text");
    QTest::newRow("PGN") << "a.pgn" << QByteArray("1. d4 *") << "";
    QTest::newRow("upper case") << "A.PGN" << QByteArray("1. d4 *") << "";
    QTest::newRow("Latin-1") << "a.pgn" << QByteArray("[White \"M\xfcller\"]\n\n1. d4 *") << "";
    QTest::newRow("plain text") << "a.txt" << QByteArray("1. d4 *") << "";
    QTest::newRow("no extension") << "partie" << QByteArray("[Event \"?\"]\n\n1. d4 *") << "";
    QTest::newRow("text") << "" << QByteArray() << "1. d4 *";
}

void TestFiles::suitableThingsCanBeDropped()
{
    QFETCH(QString, name);
    QFETCH(QByteArray, content);
    QFETCH(QString, text);
    Dropped dropped(app_->window(), name.isEmpty() ? QList<QUrl>() : QList{file(name, content)}, text);
    QVERIFY(dropped.enter());
    QVERIFY(shows("Partie hier ablegen"));
    dropped.drop();
    app_->waitForLoader();
    QCOMPARE(moveCount(), 1);
    QVERIFY(!shows("Partie hier ablegen"));
}

void TestFiles::otherThingsAreRefused_data()
{
    QTest::addColumn<QStringList>("names");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("reason");
    const QString noGame = "Diese Datei enthält keine Schachpartie";
    QTest::newRow("two files") << QStringList{"a.pgn", "b.pgn"} << "" << "Bitte nur eine Datei ablegen";
    QTest::newRow("picture") << QStringList{"a.png"} << "" << noGame;
    QTest::newRow("folder") << QStringList{"folder"} << "" << noGame;
    QTest::newRow("missing") << QStringList{"missing"} << "" << noGame;
    QTest::newRow("other text") << QStringList() << "Hallo Welt, wie geht es?" << "Hier lassen sich nur PGN, FEN und Partie-Links ablegen";
    QTest::newRow("other link") << QStringList{"https://example.org/game"} << "" << "Hier lassen sich nur PGN, FEN und Partie-Links ablegen";
}

void TestFiles::otherThingsAreRefused()
{
    QFETCH(QStringList, names);
    QFETCH(QString, text);
    QFETCH(QString, reason);
    file("a.pgn", "1. d4 *");
    file("b.pgn", "1. d4 *");
    file("a.png", "\x89PNG\r\n\x1a\n");
    QDir(folder_->path()).mkdir("folder");
    QList<QUrl> urls;
    for (const QString &name : names)
        urls << (name.startsWith("https:") ? QUrl(name) : QUrl::fromLocalFile(folder_->filePath(name)));
    Dropped dropped(app_->window(), urls, text);
    QVERIFY(!dropped.enter());
    QVERIFY(shows(reason));
    dropped.leave();
    QVERIFY(!shows(reason));
    // Some systems let go of it anyway.
    dropped.enter();
    dropped.drop();
    app_->waitForLoader();
    QCOMPARE(moveCount(), 0);
    QVERIFY(!shows(reason));
}

void TestFiles::openQuestionRefusesDrops()
{
    app_->drag("e2", "e4");
    app_->session()->newGame();
    QTRY_VERIFY(app_->itemWithText("Verwerfen"));
    Dropped dropped(app_->window(), {file("a.pgn", "1. d4 *")});
    QVERIFY(!dropped.enter());
    QVERIFY(!shows("Partie hier ablegen"));
}

void TestFiles::problemsOfFilesAreShown_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("problem");
    QTest::newRow("empty") << "empty.pgn" << "leer";
    QTest::newRow("neither PGN nor FEN") << "letter.pgn" << "weder PGN noch FEN";
    QTest::newRow("too large") << "large.pgn" << "größer als 32 MB";
    QTest::newRow("not readable") << "secret.pgn" << "nicht öffnen";
    QTest::newRow("missing") << "missing.pgn" << "nicht öffnen";
    QTest::newRow("folder") << "folder" << "nicht öffnen";
}

void TestFiles::problemsOfFilesAreShown()
{
    QFETCH(QString, name);
    QFETCH(QString, problem);
    file("empty.pgn", "");
    file("letter.pgn", "Hallo Welt, wie geht es?");
    if (name == "large.pgn")
        file("large.pgn", "1. e4 {" + QByteArray(33 * 1024 * 1024, 'x') + "} *");
    file("secret.pgn", "1. e4 *");
    QFile::setPermissions(folder_->filePath("secret.pgn"), {});
    QDir(folder_->path()).mkdir("folder");
    if (name == "secret.pgn" && QFile(folder_->filePath(name)).open(QIODevice::ReadOnly))
        QSKIP("This user may read everything.");
    app_->openArguments({"app", folder_->filePath(name)});
    app_->waitForLoader();
    QVERIFY2(app_->loader()->error().contains(problem), qPrintable(app_->loader()->error()));
    QCOMPARE(app_->window()->property("view").toString(), "load");
    QVERIFY(shows(app_->loader()->error()));
    QVERIFY(recent()->names().isEmpty());
}

void TestFiles::savesIntoItsOwnFile()
{
    const QUrl url = file("a.pgn", "1. e4 e5 *");
    app_->loadFile(url);
    app_->session()->goTo(1);
    app_->drag("c7", "c5");
    QCOMPARE(app_->window()->title(), "a.pgn (geändert) – SchachAnalyse");
    QTest::keyClick(app_->window(), Qt::Key_S, Qt::ControlModifier);
    QVERIFY(contentOf(url).contains("c5"));
    QCOMPARE(app_->window()->title(), "a.pgn – SchachAnalyse");
    QCOMPARE(QGuiApplication::topLevelWindows().size(), 1); // no dialog

    // Another name is used from then on.
    const QUrl copy = QUrl::fromLocalFile(folder_->filePath("copy.pgn"));
    QCOMPARE(app_->singleton<GameSaver>("GameSaver")->save(copy), "");
    QCOMPARE(app_->session()->file(), copy);
    QVERIFY(recent()->names().constFirst().startsWith("copy.pgn"));
    QTest::keyClick(app_->window(), Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(QGuiApplication::topLevelWindows().size() > 1);

    app_->startOver();
    QCOMPARE(app_->window()->title(), "SchachAnalyse");
    QVERIFY(app_->session()->file().isEmpty());
}

void TestFiles::savesOtherFilesOnlyUnderAnotherName_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QByteArray>("content");
    QTest::newRow("several games") << "a.pgn" << QByteArray("1. e4 *\n\n1. d4 *");
    QTest::newRow("partly unreadable") << "a.pgn" << QByteArray("1. e4 e5 (1... Ke6) 2. Nf3 *");
    QTest::newRow("position") << "a.fen" << QByteArray("4k3/8/8/8/8/8/8/4K2R w K - 0 1");
    QTest::newRow("other kind of file") << "a.txt" << QByteArray("1. e4 *");
}

void TestFiles::savesOtherFilesOnlyUnderAnotherName()
{
    QFETCH(QString, name);
    QFETCH(QByteArray, content);
    const QUrl url = file(name, content);
    app_->loadFile(url);
    if (app_->loader()->choices()->count() > 0)
        app_->loader()->choose(0);
    QCOMPARE(app_->loader()->choices()->count(), 0);
    QVERIFY(app_->session()->file().isEmpty());
    QTest::keyClick(app_->window(), Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY(QGuiApplication::topLevelWindows().size() > 1);
    QCOMPARE(contentOf(url), content);
}

void TestFiles::failedSavingIsShown()
{
    const QUrl url = file("a.pgn", "1. e4 e5 *");
    app_->loadFile(url);
    app_->drag("d2", "d4");
    QVERIFY(QFile::setPermissions(url.toLocalFile(), QFile::ReadOwner));
    if (QFile(url.toLocalFile()).open(QIODevice::ReadWrite))
        QSKIP("This user may write everything.");
    QTest::keyClick(app_->window(), Qt::Key_S, Qt::ControlModifier);
    QVERIFY(shows("Die Datei lässt sich nicht speichern. Prüfe den freien Speicher oder wähle einen anderen Ordner."));
    QVERIFY(app_->session()->isModified());
    QCOMPARE(contentOf(url), "1. e4 e5 *");

    // Nor does the question before closing lose them.
    app_->window()->close();
    QTRY_VERIFY(app_->itemWithText("In „a.pgn“ speichern"));
    app_->click(app_->itemWithText("In „a.pgn“ speichern"));
    QTRY_VERIFY(!app_->itemWithText("Verwerfen"));
    QVERIFY(app_->window()->isVisible());
    QVERIFY(app_->session()->isModified());
}

void TestFiles::questionSavesIntoTheFile()
{
    const QUrl url = file("a.pgn", "1. e4 e5 *");
    app_->loadFile(url);
    app_->drag("d2", "d4");
    app_->loader()->loadText("1. c4 *");
    app_->waitForLoader();
    QTRY_VERIFY(app_->itemWithText("In „a.pgn“ speichern"));
    app_->click(app_->itemWithText("In „a.pgn“ speichern"));
    QTRY_VERIFY(!app_->itemWithText("Verwerfen"));
    QVERIFY(contentOf(url).contains("d4"));
    QCOMPARE(moveCount(), 1);
    // The new game does not come from there.
    QVERIFY(app_->session()->file().isEmpty());
}

void TestFiles::listSurvivesARestart()
{
    app_->loadFile(file("a.pgn", "1. e4 *"));
    app_->loadFile(file("b & c.pgn", "1. d4 *\n\n1. c4 *"));
    app_->loader()->dismissChoices();
    const QStringList names = recent()->names();
    QCOMPARE(names.size(), 2);
    QVERIFY(names[0].startsWith("b & c.pgn ("));
    app_ = std::make_unique<AppWindow>();
    QVERIFY(app_->open());
    QCOMPARE(recent()->names(), names);

    // Through the menu
    QTest::keyClick(app_->window(), Qt::Key_D, Qt::AltModifier);
    QTRY_VERIFY(app_->itemWithText("Zuletzt geöffnet"));
    app_->click(app_->itemWithText("Zuletzt geöffnet"));
    app_->window()->grabWindow();
    const auto entry = [this, &names]() -> QQuickItem * {
        QString text = names[1];
        return app_->itemWithText(text);
    };
    QTRY_VERIFY(entry());
    QVERIFY(app_->itemWithText("b && c.pgn (" + QFileInfo(folder_->path()).fileName() + ")"));
    QTRY_VERIFY(app_->itemWithText("Liste leeren"));
    QTest::qWait(50);
    app_->click(entry());
    app_->waitForLoader();
    QCOMPARE(moveCount(), 1);
    QCOMPARE(app_->session()->fileName(), "a.pgn");
}

void TestFiles::listIsLimitedAndClearable()
{
    for (int i = 0; i < 10; ++i)
        app_->loadFile(file(QString("%1.pgn").arg(i), "1. e4 *"));
    app_->loadFile(QUrl::fromLocalFile(folder_->filePath("5.pgn")));
    QCOMPARE(recent()->names().size(), 8);
    QVERIFY(recent()->names()[0].startsWith("5.pgn"));
    QVERIFY(recent()->names()[1].startsWith("9.pgn"));
    recent()->clear();
    QVERIFY(recent()->names().isEmpty());
    app_ = std::make_unique<AppWindow>();
    QVERIFY(recent()->names().isEmpty());
}

void TestFiles::missingFileIsExplained()
{
    const QUrl url = file("a.pgn", "1. e4 *");
    app_->loadFile(url);
    app_->loadFile(file("b.pgn", "1. d4 d5 *"));
    QVERIFY(QFile::remove(url.toLocalFile()));
    recent()->open(1);
    QVERIFY2(app_->loader()->error().startsWith("Die Datei „a.pgn“ gibt es im Ordner"), qPrintable(app_->loader()->error()));
    QVERIFY(shows(app_->loader()->error()));
    QCOMPARE(recent()->names().size(), 1);
    QVERIFY(recent()->names()[0].startsWith("b.pgn"));
    QCOMPARE(moveCount(), 2);
}

void TestFiles::otherWindowsShareTheList()
{
    AppWindow other;
    QVERIFY(other.open());
    auto *otherRecent = other.singleton<RecentGames>("RecentGames");
    other.loadFile(file("other.pgn", "1. e4 *"));
    app_->loadFile(file("a.pgn", "1. e4 *"));
    QCOMPARE(recent()->names().size(), 2);
    QCOMPARE(otherRecent->names().size(), 1);
    otherRecent->refresh();
    QCOMPARE(otherRecent->names(), recent()->names());
}

void TestFiles::onlineGamesCanBeOpenedAgain()
{
    FakeChessCom site;
    site.addMonths(1);
    app_ = std::make_unique<AppWindow>(site.settings());
    QVERIFY(app_->open());
    app_->load("TestPlayer");
    QVERIFY(AppWindow::waitUntil([this] { return !app_->search()->isLoading(); }));
    app_->loader()->loadSearchResult(0);
    app_->waitForLoader();
    QCOMPARE(moveCount(), 3);
    QCOMPARE(recent()->names(), QStringList("TestPlayer – Opponent_0_0, 20.05.2020"));

    // Chess.com does not tell who played. The list still knows a name, so nobody is asked.
    site.archive.special["/callback/live/game/1000000"] = {500};
    app_->startOver();
    recent()->open(0);
    app_->waitForLoader();
    QCOMPARE(app_->loader()->error(), "");
    QVERIFY(!app_->loader()->isUsernameNeeded());
    QCOMPARE(moveCount(), 3);
    QCOMPARE(recent()->names().size(), 1);
    // There is no file to overwrite.
    QVERIFY(app_->session()->file().isEmpty());
}

int main(int argc, char **argv)
{
    return runAppTest<TestFiles>(argc, argv);
}
#include "tst_files.moc"
