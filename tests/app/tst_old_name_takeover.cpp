// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "engine/uci/installed_engines.h"
#include "friend/stored_seat.h"
#include "game/running_game.h"
#include "load/recent_games.h"
#include "settings/old_name_takeover.h"

#include <QDirIterator>
#include <QProcess>
#include <QRegularExpression>
#include <QScopeGuard>

namespace {

const auto kGame = QStringLiteral("/friend-games/2026-12-24 18-30 Anna - Ben.pgn");

struct Aborted
{
};

QString dataFolder() { return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation); }
QString cacheFolder() { return QStandardPaths::writableLocation(QStandardPaths::CacheLocation); }
QString piecesFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/pieces.ini"); }

// Runs something as the app with its old name.
template<typename Function>
auto asOldApp(Function function)
{
    struct Names
    {
        QString app = QCoreApplication::applicationName();
        QString organization = QCoreApplication::organizationName();
        ~Names()
        {
            QCoreApplication::setApplicationName(app);
            QCoreApplication::setOrganizationName(organization);
        }
    } const names;
    QCoreApplication::setApplicationName("SchachAnalyse");
    QCoreApplication::setOrganizationName("SchachAnalyse");
    return function();
}

void write(const QString &path, const QByteArray &content)
{
    QFile file(path);
    if (!QDir().mkpath(QFileInfo(path).path()) || !file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
        qFatal("Cannot write %s", qPrintable(path));
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

StoredSeat seat(char letter)
{
    StoredSeat seat;
    seat.access.secret = QByteArray(32, letter);
    seat.access.token = QByteArray(32, char(letter + 1));
    return seat;
}

QByteArray token()
{
    const std::optional<StoredSeat> seat = SeatStore(dataFolder()).load();
    return seat ? seat->access.token : QByteArray();
}

// Everything that the app with the current name has stored, apart from its locks and the settings
QMap<QString, QByteArray> storedFiles()
{
    QMap<QString, QByteArray> files;
    for (const QString &folder : {dataFolder(), QFileInfo(piecesFile()).path(), cacheFolder()}) {
        QDirIterator entries(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (entries.hasNext()) {
            const QString file = entries.next();
            if (!file.endsWith(".lock"))
                files.insert(file.mid(folder.size()), read(file));
        }
    }
    return files;
}

QMap<QString, QVariant> storedSettings()
{
    QSettings settings;
    settings.setFallbacksEnabled(false);
    QMap<QString, QVariant> values;
    for (const QString &key : settings.allKeys())
        values.insert(key, settings.value(key));
    return values;
}

QString markerFile() { return dataFolder() + QStringLiteral("/takeover-unfinished"); }

// Nobody can read a file or write into a folder any more. Returns false where that is impossible.
bool makeUnusable(const QString &path)
{
#ifdef Q_OS_UNIX
    if (QFileInfo(path).isDir())
        return QFile::setPermissions(path, QFile::ReadOwner | QFile::ExeOwner) && !QFileInfo(path).isWritable();
    return QFile::setPermissions(path, {}) && !QFileInfo(path).isReadable();
#else
    return false;
#endif
}

void makeUsable(const QString &path)
{
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

void removeEverything()
{
    QSettings().clear();
    for (const QString &folder : {dataFolder(), QFileInfo(piecesFile()).path(), cacheFolder()})
        QDir(folder).removeRecursively();
}

} // namespace

class TestOldNameTakeover : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void everythingIsTakenOver();
    void windowUsesIt();
    void secondStartChangesNothing();
    void nothingOldLeavesNothingBehind();
    void newDataStays_data();
    void newDataStays();
    void abortLosesNothing();
    void unfinishedTakeoverKeepsNewSettings();
    void addressesLeadToTheCopies();
    void linkedFolderIsRecognized();
    void runningGameStaysInTheOldApp();
    void unfinishedDownloadsStayBehind();
    void systemSettingsDoNotCount();
    void secondWindowMayWriteSettingsMeanwhile();
    void unreadableFileArrivesLater();
    void unwritableSettingsArriveLater();
    void seatArrivesLater();
    void threeAttemptsAreEnough();

private:
    static void useOldApp();
    static void expectEverything();
};

void TestOldNameTakeover::init()
{
    removeEverything();
    asOldApp(removeEverything);
}

// Leaves behind what the app stores under its old name.
void TestOldNameTakeover::useOldApp()
{
    asOldApp([] {
        write(dataFolder() + kGame, "1. e4 e5 *");
        write(dataFolder() + "/stockfish/20/" + engineProgramName(), "program");
        QFile::setPermissions(installedEngineProgram("20"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        write(installedEngineLicense("20"), "license");
        write(piecesFile(), "[pieces]\nwK=PHN2Zy8+\n");
        write(cacheFolder() + "/analysis.cache", "analysis");
        write(cacheFolder() + "/chess.com/a.response", "response");
        SeatStore(dataFolder()).save(seat('a'));

        QSettings settings;
        settings.setValue("analysis/engine", "20");
        settings.setValue("analysis/threads", 3);
        settings.setValue("friend/name", "Anna");
        settings.setValue("search/players", QStringList{"anna", "ben"});
        settings.setValue("window/geometry", QRect(10, 20, 800, 700));
        settings.beginWriteArray("load/recentGames", 2);
        settings.setArrayIndex(0);
        settings.setValue("address", QUrl::fromLocalFile(dataFolder() + kGame));
        settings.setArrayIndex(1);
        settings.setValue("address", QUrl("https://www.chess.com/game/live/1?username=anna"));
        settings.setValue("players", "Anna – Ben");
        settings.endArray();
    });
}

void TestOldNameTakeover::expectEverything()
{
    QCOMPARE(read(dataFolder() + kGame), "1. e4 e5 *");
    QCOMPARE(installedEngineVersions(), QStringList{"20"}); // only if it can be started
    QCOMPARE(read(installedEngineLicense("20")), "license");
    QCOMPARE(read(piecesFile()), "[pieces]\nwK=PHN2Zy8+\n");
    QCOMPARE(read(cacheFolder() + "/analysis.cache"), "analysis");
    QCOMPARE(read(cacheFolder() + "/chess.com/a.response"), "response");
    QCOMPARE(token(), seat('a').access.token);
    for (const QString &file : storedFiles().keys())
        QVERIFY2(!file.endsWith(".part") && !file.contains("unfinished"), qPrintable(file));

    QMap<QString, QVariant> settings = asOldApp(storedSettings);
    QCOMPARE(settings.size(), 9);
    settings["load/recentGames/1/address"] = QUrl::fromLocalFile(dataFolder() + kGame);
    QCOMPARE(storedSettings(), settings);
}

void TestOldNameTakeover::everythingIsTakenOver()
{
    useOldApp();
    QMap<QString, QByteArray> oldFiles = asOldApp(storedFiles);
    const QMap<QString, QVariant> oldSettings = asOldApp(storedSettings);
    OldNameTakeover().run();
    expectEverything();
    // The old app still has everything, except for the seat, which nobody may hold twice.
    QVERIFY(oldFiles.remove("/friend-game.json"));
    QCOMPARE(asOldApp(storedFiles), oldFiles);
    QCOMPARE(asOldApp(storedSettings), oldSettings);
}

void TestOldNameTakeover::windowUsesIt()
{
    useOldApp();
    OldNameTakeover().run();
    SeatStore(dataFolder()).remove(); // would lock the app
    AppWindow app;
    QVERIFY(app.open());
    auto *recent = app.singleton<RecentGames>("RecentGames");
    QCOMPARE(recent->names().size(), 2);
    recent->open(0);
    app.waitForLoader();
    QCOMPARE(app.window()->title(), "2026-12-24 18-30 Anna - Ben.pgn – OwlMate");
}

void TestOldNameTakeover::secondStartChangesNothing()
{
    useOldApp();
    OldNameTakeover().run();
    QSettings().setValue("friend/name", "Anna-Lena");
    QSettings().remove("analysis/threads");
    QVERIFY(QFile::remove(dataFolder() + kGame));
    const QMap<QString, QByteArray> files = storedFiles();
    const QMap<QString, QVariant> settings = storedSettings();
    OldNameTakeover([] { QFAIL("There is nothing to do."); }).run();
    QCOMPARE(storedFiles(), files);
    QCOMPARE(storedSettings(), settings);
}

void TestOldNameTakeover::nothingOldLeavesNothingBehind()
{
    OldNameTakeover([] { QFAIL("There is nothing to do."); }).run();
    QVERIFY(!QFileInfo::exists(dataFolder()));
    QVERIFY(!asOldApp([] { return QFileInfo::exists(dataFolder()); }));
    QCOMPARE(storedSettings(), {});
}

void TestOldNameTakeover::newDataStays_data()
{
    QTest::addColumn<QString>("file");
    QTest::newRow("setting") << "";
    QTest::newRow("game") << dataFolder() + "/friend-games/a.pgn";
    QTest::newRow("engine") << dataFolder() + "/stockfish/21/stockfish";
    QTest::newRow("pieces") << piecesFile();
    QTest::newRow("seat") << dataFolder() + "/friend-game.json";
}

void TestOldNameTakeover::newDataStays()
{
    QFETCH(QString, file);
    useOldApp();
    if (file.isEmpty())
        QSettings().setValue("friend/name", "Ben");
    else
        write(file, "new");
    const QMap<QString, QByteArray> files = storedFiles();
    const QMap<QString, QVariant> settings = storedSettings();
    const QMap<QString, QByteArray> oldFiles = asOldApp(storedFiles);
    OldNameTakeover([] { QFAIL("Nothing may change."); }).run();
    QCOMPARE(storedFiles(), files);
    QCOMPARE(storedSettings(), settings);
    QCOMPARE(asOldApp(storedFiles), oldFiles);
}

// At every single step
void TestOldNameTakeover::abortLosesNothing()
{
    int steps = 0;
    for (bool aborted = true; aborted; ++steps) {
        init();
        useOldApp();
        const QMap<QString, QByteArray> oldFiles = asOldApp(storedFiles);
        const QMap<QString, QVariant> oldSettings = asOldApp(storedSettings);
        aborted = false;
        try {
            OldNameTakeover([left = steps]() mutable {
                if (left-- == 0)
                    throw Aborted();
            }).run();
        } catch (const Aborted &) {
            aborted = true;
        }
        QCOMPARE(asOldApp(storedSettings), oldSettings);
        QMap<QString, QByteArray> left = asOldApp(storedFiles);
        // The seat is always in one of the two places.
        if (!left.contains("/friend-game.json")) {
            QCOMPARE(token(), seat('a').access.token);
            left.insert("/friend-game.json", oldFiles["/friend-game.json"]);
        }
        QCOMPARE(left, oldFiles);
        OldNameTakeover().run();
        expectEverything();
        if (QTest::currentTestFailed())
            qFatal("After an abort at step %d", steps);
        QVERIFY(!asOldApp([] { return QFileInfo::exists(dataFolder() + "/friend-game.json"); }));
    }
    QVERIFY(steps > 20);
}

// The app starts even if something could not be taken over, for example because the disk was full. What the user has
// stored since then stays when the next start tries again.
void TestOldNameTakeover::unfinishedTakeoverKeepsNewSettings()
{
    useOldApp();
    write(markerFile(), {});
    write(dataFolder() + kGame, "new");
    QSettings().setValue("friend/name", "Ben");
    OldNameTakeover().run();
    QCOMPARE(QSettings().value("friend/name").toString(), "Ben");
    QCOMPARE(QSettings().value("analysis/threads").toInt(), 3);
    QCOMPARE(read(dataFolder() + kGame), "new");
    QVERIFY(!QFileInfo::exists(markerFile()));
}

void TestOldNameTakeover::addressesLeadToTheCopies()
{
    useOldApp();
    const QString folder = asOldApp(dataFolder);
    const QString cache = asOldApp(cacheFolder);
    const QString own = folder + "/own.pgn"; // Somebody has saved a game there. It is not copied.
    write(own, "1. d4 *");
    asOldApp([&] {
        QSettings settings;
        settings.setValue("test/engine", QDir::toNativeSeparators(installedEngineProgram("20")));
        settings.setValue("test/pieces", piecesFile());
        settings.setValue("test/folder", folder);
        settings.setValue("test/list", QStringList{folder + kGame, "Anna"});
        settings.setValue("test/cache", cache + "/analysis.cache");
        settings.setValue("test/own", QUrl::fromLocalFile(own));
        settings.setValue("test/deleted", folder + "/friend-games/deleted.pgn");
        settings.setValue("test/similar", folder + "2/a.pgn");
        settings.setValue("test/text", "SchachAnalyse/SchachAnalyse");
    });
    OldNameTakeover().run();
    const QSettings settings;
    QCOMPARE(settings.value("test/engine").toString(), QDir::toNativeSeparators(installedEngineProgram("20")));
    QCOMPARE(settings.value("test/pieces").toString(), piecesFile());
    QCOMPARE(settings.value("test/folder").toString(), dataFolder());
    QCOMPARE(settings.value("test/list").toStringList(), (QStringList{dataFolder() + kGame, "Anna"}));
    QCOMPARE(settings.value("test/cache").toString(), cacheFolder() + "/analysis.cache");
    QCOMPARE(settings.value("test/own").toUrl(), QUrl::fromLocalFile(own));
    QCOMPARE(settings.value("test/deleted").toString(), dataFolder() + "/friend-games/deleted.pgn");
    QCOMPARE(settings.value("test/similar").toString(), folder + "2/a.pgn");
    QCOMPARE(settings.value("test/text").toString(), "SchachAnalyse/SchachAnalyse");
}

// Recent games have addresses without links, for example if the home folder is on another disk.
void TestOldNameTakeover::linkedFolderIsRecognized()
{
#ifndef Q_OS_UNIX
    QSKIP("Windows needs special rights for links.");
#endif
    useOldApp();
    const QTemporaryDir disk;
    const QString real = QFileInfo(disk.path()).canonicalFilePath() + "/data";
    const QString folder = asOldApp(dataFolder);
    QVERIFY(QProcess::execute("mv", {folder, real}) == 0); // may be another file system
    QVERIFY(QFile::link(real, folder));
    asOldApp([&] { QSettings().setValue("load/recentGames/1/address", QUrl::fromLocalFile(real + kGame)); });
    OldNameTakeover().run();
    QCOMPARE(QSettings().value("load/recentGames/1/address").toUrl(),
             QUrl::fromLocalFile(QFileInfo(dataFolder()).canonicalFilePath() + kGame));
    QVERIFY(QFile::remove(folder));
}

void TestOldNameTakeover::runningGameStaysInTheOldApp()
{
    useOldApp();
    RunningGame game(asOldApp(dataFolder) + "/running-games");
    QVERIFY(game.setRunning(true));
    OldNameTakeover().run();
    QCOMPARE(token(), QByteArray());
    QCOMPARE(asOldApp(token), seat('a').access.token);
    // Everything else is safe to copy meanwhile.
    QCOMPARE(QSettings().value("friend/name").toString(), "Anna");
    QCOMPARE(read(dataFolder() + kGame), "1. e4 e5 *");
}

void TestOldNameTakeover::unfinishedDownloadsStayBehind()
{
    useOldApp();
    const QString engines = asOldApp(installedEnginesFolder);
    write(engines + "/download-0123456789abcdef", "half");
    write(engines + "/unpacked-0123456789ab/stockfish", "untested");
    OldNameTakeover().run();
    QCOMPARE(QDir(installedEnginesFolder()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList{"20"});
}

// macOS stores some in the same place.
void TestOldNameTakeover::systemSettingsDoNotCount()
{
    useOldApp();
    const QStringList keys{"NSNavLastRootDirectory", "AppleLanguages", "com/apple/trackpad"};
    for (const QString &key : keys) {
        QSettings().setValue(key, "new");
        asOldApp([&] { QSettings().setValue(key, "old"); });
    }
    asOldApp([] { QSettings().setValue("NSOldOne", "old"); });
    OldNameTakeover().run();
    QCOMPARE(QSettings().value("friend/name").toString(), "Anna");
    for (const QString &key : keys)
        QCOMPARE(QSettings().value(key).toString(), "new");
    QVERIFY(!QSettings().contains("NSOldOne"));
}

// It has waited too long and has started without the old settings.
void TestOldNameTakeover::secondWindowMayWriteSettingsMeanwhile()
{
    useOldApp();
    int steps = 0;
    OldNameTakeover([&steps] {
        if (++steps == 2)
            QSettings().setValue("window/geometry", QRect(1, 2, 1360, 860));
    }).run();
    QCOMPARE(QSettings().value("window/geometry").toRect(), QRect(1, 2, 1360, 860));
    QCOMPARE(QSettings().value("friend/name").toString(), "Anna");

    // The same if the first window has crashed right after its first step
    init();
    useOldApp();
    int left = 1;
    try {
        OldNameTakeover([&left] {
            if (left-- == 0)
                throw Aborted();
        }).run();
        QFAIL("It has to be aborted.");
    } catch (const Aborted &) {
    }
    QSettings().setValue("window/geometry", QRect(1, 2, 1360, 860));
    OldNameTakeover().run();
    QCOMPARE(QSettings().value("window/geometry").toRect(), QRect(1, 2, 1360, 860));
    QCOMPARE(QSettings().value("friend/name").toString(), "Anna");
}

void TestOldNameTakeover::unreadableFileArrivesLater()
{
    useOldApp();
    const QString license = asOldApp([] { return installedEngineLicense("20"); });
    if (!makeUnusable(license))
        QSKIP("Permissions have no effect here.");
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot take over .*/20"));
    OldNameTakeover().run();
    // Everything else has arrived.
    QCOMPARE(QDir(installedEnginesFolder()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), {});
    QCOMPARE(QSettings().value("friend/name").toString(), "Anna");
    QCOMPARE(token(), seat('a').access.token);

    // The user goes on with it.
    QVERIFY(QFile::remove(dataFolder() + kGame));
    SeatStore(dataFolder()).remove();
    QSettings().remove("friend/name");
    QSettings().setValue("analysis/threads", 5);

    makeUsable(license);
    OldNameTakeover().run();
    QCOMPARE(installedEngineVersions(), QStringList{"20"});
    QVERIFY(!QFileInfo::exists(dataFolder() + kGame));
    QCOMPARE(token(), QByteArray());
    QVERIFY(!QSettings().contains("friend/name"));
    QCOMPARE(QSettings().value("analysis/threads").toInt(), 5);
    QVERIFY(!QFileInfo::exists(markerFile()));
}

void TestOldNameTakeover::unwritableSettingsArriveLater()
{
    useOldApp();
    const QString file = QSettings().fileName();
    const QString folder = QFileInfo(file).path();
    QVERIFY(QDir().mkpath(folder) && QDir().mkpath(dataFolder())); // The one may be inside the other.
    QFile::remove(file);
    if (!makeUnusable(folder))
        QSKIP("Permissions have no effect here.");
    const auto restore = qScopeGuard([&folder] { makeUsable(folder); });
    QTest::ignoreMessage(QtWarningMsg, "Cannot store the settings of the app under its new name.");
    OldNameTakeover().run();
    QVERIFY(QFileInfo::exists(markerFile()));
    QCOMPARE(read(dataFolder() + kGame), "1. e4 e5 *");
    QSettings().clear(); // Qt remembers them for this process, but not for the next one.

    makeUsable(folder);
    QVERIFY(!QFileInfo::exists(file));
    OldNameTakeover().run();
    QVERIFY(QFileInfo::exists(file));
    expectEverything();
}

void TestOldNameTakeover::seatArrivesLater()
{
    useOldApp();
    const QString obstacle = dataFolder() + "/friend-game.json/a";
    QTest::ignoreMessage(QtWarningMsg, "Cannot take over the seat in the interrupted game.");
    int steps = 0;
    OldNameTakeover([&] {
        if (++steps == 2) // Before, it would count as a stored game.
            write(obstacle, {});
    }).run();
    QCOMPARE(asOldApp(token), seat('a').access.token);
    QVERIFY(QDir(dataFolder() + "/friend-game.json").removeRecursively());
    OldNameTakeover().run();
    expectEverything();
    QCOMPARE(asOldApp(token), QByteArray());
}

void TestOldNameTakeover::threeAttemptsAreEnough()
{
    useOldApp();
    const QString license = asOldApp([] { return installedEngineLicense("20"); });
    if (!makeUnusable(license))
        QSKIP("Permissions have no effect here.");
    for (int attempt = 1; attempt <= 3; ++attempt) {
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Cannot take over .*/20"));
        OldNameTakeover().run();
    }
    makeUsable(license);
    // Not even if nothing is left under the new name
    QSettings().clear();
    QVERIFY(QDir(dataFolder() + "/friend-games").removeRecursively());
    QVERIFY(QFile::remove(piecesFile()));
    SeatStore(dataFolder()).remove();
    OldNameTakeover([] { QFAIL("Nobody may try again."); }).run();
    QCOMPARE(storedSettings(), {});
    QCOMPARE(asOldApp([] { return installedEngineVersions(); }), QStringList{"20"});
}

int main(int argc, char *argv[])
{
    return runAppTest<TestOldNameTakeover>(argc, argv);
}

#include "tst_old_name_takeover.moc"
