// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/create_engine.h"
#include "engine/uci/installed_engines.h"
#include "engine/update/engine_updater.h"
#include "fake_github.h"
#include "tests/app/analysis/child_processes.h"

#include <QElapsedTimer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <thread>

#ifdef Q_OS_UNIX
#include <csignal>
#include <fcntl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

using State = EngineUpdater::State;
using Code = UpdateError::Code;

// From the search for a release to the installed program, with servers on this computer.
class TestEngineUpdater : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void findsTheNewestRelease();
    void explainsFailedSearches_data();
    void explainsFailedSearches();
    void installs();
    void installsFromZip();
    void refusesForeignServers_data();
    void refusesForeignServers();
    void sendsNothingPersonal();
    void installsOnlyWhatIsVerified_data();
    void installsOnlyWhatIsVerified();
    void refusesCutOffChecksums();
    void refusesBadArchives_data();
    void refusesBadArchives();
    void continuesAfterALostConnection_data();
    void continuesAfterALostConnection();
    void startsAgainIfTheRestIsWrong();
    void limitsTheDownload();
    void canBeCancelled_data();
    void canBeCancelled();
    void neverWaitsForTheThread_data();
    void neverWaitsForTheThread();
    void needsSpace();
    void noticesAFullDisk();
    void needsPermission();
    void removesWhatFailsTheTrial_data();
    void removesWhatFailsTheTrial();
    void removes();
    void waitsUntilNothingUsesIt();
    void neverDeletesThroughLinks_data();
    void neverDeletesThroughLinks();
    void onlyOneWindowChangesSomething();
    void cleansUpAfterACrash();
    void endsWithTheApp();
    void listsInstalledVersions();
    void missingVersionFails();

private:
    // Files of the app apart from the lock
    QStringList files() const
    {
        QStringList names = QDir(installedEnginesFolder()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
        names.removeOne("lock");
        return names;
    }
    Release newest(EngineUpdater &updater)
    {
        QSignalSpy checked(&updater, &EngineUpdater::checked);
        updater.check();
        if (!checked.wait())
            qFatal("No release");
        return checked.constFirst().constFirst().value<Release>();
    }
    std::optional<UpdateError> failure(EngineUpdater &updater, const Release &release)
    {
        QSignalSpy failed(&updater, &EngineUpdater::failed);
        QSignalSpy installed(&updater, &EngineUpdater::installed);
        updater.install(release);
        const bool ended = QTest::qWaitFor([&] { return !failed.isEmpty() || !installed.isEmpty(); }, 20'000);
        if (!ended || failed.isEmpty() || updater.state() != State::Idle)
            return std::nullopt;
        return failed.constFirst().constFirst().value<UpdateError>();
    }
    bool installs(EngineUpdater &updater, const Release &release)
    {
        QSignalSpy installed(&updater, &EngineUpdater::installed);
        QSignalSpy failed(&updater, &EngineUpdater::failed);
        updater.install(release);
        if (!QTest::qWaitFor([&] { return !failed.isEmpty() || !installed.isEmpty(); }, 20'000) || installed.isEmpty()) {
            if (!failed.isEmpty())
                qWarning().noquote() << failed.constFirst().constFirst().value<UpdateError>().details;
            return false;
        }
        return updater.state() == State::Idle && installed.constFirst().constFirst().toString() == release.version;
    }

    std::unique_ptr<QTemporaryDir> home_;
    std::unique_ptr<FakeGitHub> github_;
};

void TestEngineUpdater::init()
{
    home_ = std::make_unique<QTemporaryDir>();
#ifdef Q_OS_LINUX
    qputenv("XDG_DATA_HOME", home_->path().toUtf8());
    QVERIFY(installedEnginesFolder().startsWith(home_->path()));
#else
    // Never the folder of the user
    QStandardPaths::setTestModeEnabled(true);
    QVERIFY(installedEnginesFolder().contains("qttest"));
    QVERIFY(QDir(installedEnginesFolder()).removeRecursively());
#endif
    github_ = std::make_unique<FakeGitHub>();
}

void TestEngineUpdater::cleanup()
{
    // No program is left, whatever happened.
    if (childProcesses() >= 0)
        QTRY_COMPARE(childProcesses(), 0);
}

void TestEngineUpdater::findsTheNewestRelease()
{
    github_->addStockfish("20");
    github_->addRelease("stockfish-dev-20261224", {"x"}, true);
    github_->addRelease("sf_19", {"x"});
    EngineUpdater updater(github_->settings());
    const Release release = newest(updater);
    QCOMPARE(release.version, "20");
    QCOMPARE(release.sha256.size(), 32);
    QCOMPARE(updater.state(), State::Idle);
    QCOMPARE(github_->site.paths(), QStringList{"/repos/official-stockfish/Stockfish/releases?per_page=20"});
    QVERIFY(files().isEmpty());
}

void TestEngineUpdater::explainsFailedSearches_data()
{
    QTest::addColumn<TestResponse>("answer");
    QTest::addColumn<int>("code");
    const QByteArray reset = QByteArray::number(QDateTime::currentSecsSinceEpoch() + 600);
    QTest::newRow("limit") << TestResponse{.status = 403, .headers = {"X-RateLimit-Remaining: 0", "X-RateLimit-Reset: " + reset}} << int(Code::RateLimited);
    QTest::newRow("too many") << TestResponse{.status = 429, .headers = {"Retry-After: 600"}} << int(Code::RateLimited);
    QTest::newRow("forbidden") << TestResponse{.status = 403} << int(Code::ServerFailure);
    QTest::newRow("failure") << TestResponse{.status = 500} << int(Code::ServerFailure);
    QTest::newRow("not found") << TestResponse{.status = 404} << int(Code::ServerFailure);
    QTest::newRow("nonsense") << TestResponse{.body = "<html>"} << int(Code::InvalidAnswer);
    QTest::newRow("huge") << TestResponse{.body = QByteArray(9 * 1024 * 1024, ' ')} << int(Code::InvalidAnswer);
    QTest::newRow("breaks off") << TestResponse{.body = "[", .breaksOff = true} << int(Code::ConnectionLost);
    QTest::newRow("no answer") << TestResponse{.hangs = true} << int(Code::NoConnection);
    QTest::newRow("redirect") << TestResponse{.status = 302, .headers = {"Location: http://127.0.0.1:1/"}} << int(Code::RedirectRefused);
}

void TestEngineUpdater::explainsFailedSearches()
{
    QFETCH(TestResponse, answer);
    github_->listAnswer = answer;
    UpdateSettings settings = github_->settings();
    if (answer.hangs)
        settings.timeout = std::chrono::milliseconds(200);
    EngineUpdater updater(settings);
    QSignalSpy failed(&updater, &EngineUpdater::failed);
    updater.check();
    QVERIFY(failed.wait());
    const auto error = failed.constFirst().constFirst().value<UpdateError>();
    QTEST(int(error.code), "code");
    if (error.code == Code::RateLimited)
        QVERIFY(qAbs(QDateTime::currentDateTimeUtc().secsTo(error.retryAt) - 600) < 5);
    QCOMPARE(updater.state(), State::Idle);

    github_->site.stop();
    updater.check();
    QVERIFY(failed.wait());
    QCOMPARE(failed.constLast().constFirst().value<UpdateError>().code, Code::NoConnection);
}

void TestEngineUpdater::installs()
{
    github_->addStockfish("20");
    EngineUpdater updater(github_->settings());
    QList<State> states;
    bool early = false;
    connect(&updater, &EngineUpdater::stateChanged, this, [&] {
        states << updater.state();
        // Until the very end, nobody can choose it.
        if (updater.state() != State::Idle)
            early |= !installedEngineVersions().isEmpty();
    });
    const Release release = newest(updater);
    QVERIFY(installs(updater, release));
    QVERIFY(!early);
    QCOMPARE(states, QList({State::Checking, State::Idle, State::Downloading, State::Verifying, State::Testing, State::Idle}));
    QCOMPARE(files(), QStringList{"20"});
    QCOMPARE(QDir(installedEnginesFolder() + "/20").entryList(QDir::Files), QStringList({"Copying.txt", engineProgramName()}));
    QCOMPARE(installedEngineVersions(), QStringList{"20"});
    QCOMPARE(updater.downloadedBytes(release), 0);

    const std::unique_ptr<Engine> engine = createEngine("20");
    engine->start();
    QTRY_COMPARE(engine->state(), Engine::State::Ready);
    QCOMPARE(engine->identity().version, "20");

    // A second attempt, for example from another window, finds it already there.
    const int downloads = github_->downloads();
    QVERIFY(installs(updater, release));
    QCOMPARE(github_->downloads(), downloads);
    // Not if the program is missing
    QVERIFY(QFile::remove(installedEngineProgram("20")));
    QVERIFY(installs(updater, release));
    QCOMPARE(installedEngineVersions(), QStringList{"20"});
}

void TestEngineUpdater::installsFromZip()
{
#ifdef Q_OS_WIN
    QSKIP("Needs a shell script as program");
#endif
    github_->addRelease("sf_20", {.archive = zip(FakeGitHub::contents(fakeStockfish("20"))), .name = "stockfish-test.zip"});
    UpdateSettings settings = github_->settings();
    settings.fileExtension = ".zip";
    EngineUpdater updater(settings);
    QVERIFY(installs(updater, newest(updater)));
    QCOMPARE(github_->site.paths().constLast(), "/official-stockfish/Stockfish/releases/download/sf_20/stockfish-test.zip");
}

void TestEngineUpdater::refusesForeignServers_data()
{
    QTest::addColumn<QByteArray>("location");
    QTest::newRow("other server") << QByteArray("http://127.0.0.1:1/file");
    QTest::newRow("other name") << QByteArray("https://github.com.example.com/file");
    QTest::newRow("file") << QByteArray("file:///etc/passwd");
}

void TestEngineUpdater::refusesForeignServers()
{
    QFETCH(QByteArray, location);
    github_->addStockfish("20");
    github_->downloadAnswer = TestResponse{.status = 302, .headers = {"Location: " + location}};
    EngineUpdater updater(github_->settings());
    const std::optional<UpdateError> error = failure(updater, newest(updater));
    QVERIFY(error);
    QCOMPARE(error->code, Code::RedirectRefused);

    // The addresses that the app really uses are encrypted, and all of them belong to GitHub.
    const UpdateSettings real;
    for (const QUrl &server : QList<QUrl>{real.api, real.site} + real.storage) {
        QCOMPARE(server.scheme(), "https");
        QVERIFY(server.host() == "github.com" || server.host() == "api.github.com" || server.host().endsWith(".githubusercontent.com"));
    }
}

void TestEngineUpdater::sendsNothingPersonal()
{
    github_->addStockfish("20");
    github_->listAnswer = TestResponse{.body = QJsonDocument(github_->releases).toJson(), .headers = {"Set-Cookie: id=1"}};
    EngineUpdater updater(github_->settings());
    QVERIFY(installs(updater, newest(updater)));
    for (const TestRequest &request : github_->site.requests + github_->storage.requests) {
        QVERIFY(!request.headers.contains("cookie"));
        QCOMPARE(request.headers.value("user-agent"), "App/1.2.3");
    }
}

void TestEngineUpdater::installsOnlyWhatIsVerified_data()
{
    QTest::addColumn<QString>("digest");
    QTest::addColumn<qint64>("size");
    QTest::addColumn<int>("code");
    QTest::newRow("wrong checksum") << QString("sha256:" + QString(64, 'a')) << qint64(-1) << int(Code::WrongChecksum);
    QTest::newRow("no checksum") << QString() << qint64(-1) << int(Code::NoChecksum);
    QTest::newRow("other checksum") << QString("md5:" + QString(32, 'a')) << qint64(-1) << int(Code::NoChecksum);
    QTest::newRow("no file") << QString("sha256:" + QString(64, 'a')) << qint64(0) << int(Code::NoFile);
    QTest::newRow("too large") << QString("sha256:" + QString(64, 'a')) << qint64(300'000'001) << int(Code::TooLarge);
}

void TestEngineUpdater::installsOnlyWhatIsVerified()
{
    QFETCH(QString, digest);
    QFETCH(qint64, size);
    QFETCH(int, code);
    github_->addRelease("sf_20", {.archive = tarGz(FakeGitHub::contents(fakeStockfish("20"))), .digest = digest, .size = size});
    EngineUpdater updater(github_->settings());
    QSignalSpy states(&updater, &EngineUpdater::stateChanged);
    bool started = false;
    connect(&updater, &EngineUpdater::stateChanged, this, [&] { started |= updater.state() == State::Testing; });
    const std::optional<UpdateError> error = failure(updater, newest(updater));
    QVERIFY(error);
    QCOMPARE(int(error->code), code);
    QCOMPARE(github_->downloads(), code == int(Code::WrongChecksum) ? 1 : 0);
    QVERIFY(!started);
    QVERIFY(files().isEmpty());
}

// The release may also come from the settings, where anything can be written.
void TestEngineUpdater::refusesCutOffChecksums()
{
    EngineUpdater updater(github_->settings());
    for (const QByteArray &sum : {QByteArray("ab"), QByteArray(31, 'a'), QByteArray(33, 'a')}) {
        const Release release{"20", 100, sum};
        QCOMPARE(updater.downloadedBytes(release), 0);
        const std::optional<UpdateError> error = failure(updater, release);
        QVERIFY(error);
        QCOMPARE(error->code, Code::NoChecksum);
    }
    QVERIFY(github_->site.requests.isEmpty());
}

void TestEngineUpdater::refusesBadArchives_data()
{
    QTest::addColumn<QByteArray>("archive");
    QTest::addColumn<int>("code");
    QList<ArchiveEntry> entries = FakeGitHub::contents(fakeStockfish("20"));
    QTest::newRow("outside") << tarGz(entries + QList<ArchiveEntry>{{"../../evil", "x"}}) << int(Code::UnsafeArchive);
    QTest::newRow("link") << zip(entries + QList<ArchiveEntry>{{"stockfish/link", {}, '2', "/etc"}}) << int(Code::UnsafeArchive);
    entries.removeAt(4);
    QTest::newRow("no program") << tarGz(entries) << int(Code::DamagedArchive);
    QTest::newRow("not an archive") << QByteArray("<html>") << int(Code::DamagedArchive);
}

void TestEngineUpdater::refusesBadArchives()
{
    QFETCH(QByteArray, archive);
    github_->addRelease("sf_20", {archive});
    EngineUpdater updater(github_->settings());
    const std::optional<UpdateError> error = failure(updater, newest(updater));
    QVERIFY(error);
    QTEST(int(error->code), "code");
    QVERIFY(files().isEmpty());
    QVERIFY(!QFileInfo::exists(home_->filePath("evil")));
}

void TestEngineUpdater::continuesAfterALostConnection_data()
{
    QTest::addColumn<bool>("supportsParts");
    QTest::newRow("continues") << true;
    QTest::newRow("server starts again") << false;
}

void TestEngineUpdater::continuesAfterALostConnection()
{
    QFETCH(bool, supportsParts);
    github_->addStockfish("20");
    const qsizetype half = github_->archive.size() / 2;
    github_->storageAnswer = [&](const TestRequest &) { return TestResponse{.body = github_->archive.first(half), .breaksOff = true}; };
    EngineUpdater updater(github_->settings());
    const Release release = newest(updater);
    const std::optional<UpdateError> error = failure(updater, release);
    QVERIFY(error);
    QCOMPARE(error->code, Code::ConnectionLost);
    QCOMPARE(updater.downloadedBytes(release), half);
    QCOMPARE(files().size(), 1);

    // Also after a restart
    EngineUpdater restarted(github_->settings());
    QCOMPARE(restarted.downloadedBytes(release), half);
    github_->storageAnswer = [&](const TestRequest &request) {
        return supportsParts ? github_->part(request) : TestResponse{.body = github_->archive};
    };
    QList<qint64> progress;
    connect(&restarted, &EngineUpdater::progressed, this, [&](qint64 bytes) { progress << bytes; });
    QVERIFY(installs(restarted, release));
    QCOMPARE(github_->storage.requests.constLast().headers.value("range"), "bytes=" + QByteArray::number(half) + '-');
    QCOMPARE(progress.constLast(), release.size);
    QVERIFY(std::ranges::is_sorted(progress));
    QCOMPARE(files(), QStringList{"20"});
}

void TestEngineUpdater::startsAgainIfTheRestIsWrong()
{
    github_->addStockfish("20");
    EngineUpdater updater(github_->settings());
    const Release release = newest(updater);
    QVERIFY(QDir().mkpath(installedEnginesFolder()));
    const QString path = installedEnginesFolder() + "/download-" + QString::fromLatin1(release.sha256.toHex().first(16));
    const auto prepare = [&](const QByteArray &content) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
    };
    // The server does not know this part.
    prepare("abc");
    int answers = 0;
    github_->storageAnswer = [&](const TestRequest &request) {
        ++answers;
        return request.headers.contains("range") ? TestResponse{.status = 416} : TestResponse{.body = github_->archive};
    };
    QVERIFY(installs(updater, release));
    QCOMPARE(answers, 2);
    QVERIFY(QDir(installedEnginesFolder() + "/20").removeRecursively());

    // A part that somebody has changed
    prepare("abc");
    github_->storageAnswer = {};
    const std::optional<UpdateError> error = failure(updater, release);
    QVERIFY(error);
    QCOMPARE(error->code, Code::WrongChecksum);
    QVERIFY(files().isEmpty());
    // Another part than the one that was asked for
    prepare("abc");
    github_->storageAnswer = [&](const TestRequest &) {
        return TestResponse{.status = 206, .body = github_->archive.sliced(5), .headers = {"Content-Range: bytes 5-10/11"}};
    };
    QCOMPARE(failure(updater, release)->code, Code::InvalidAnswer);

    // Larger than the file can be, and left over from another version
    prepare(QByteArray(release.size + 1, 'x'));
    QFile other(installedEnginesFolder() + "/download-0123456789abcdef");
    QVERIFY(other.open(QIODevice::WriteOnly));
    github_->storageAnswer = {};
    QVERIFY(installs(updater, release));
    QVERIFY(!github_->storage.requests.constLast().headers.contains("range"));
    QCOMPARE(files(), QStringList{"20"});
}

void TestEngineUpdater::limitsTheDownload()
{
    github_->addStockfish("20");
    github_->storageAnswer = [&](const TestRequest &) { return TestResponse{.body = github_->archive + QByteArray(3'000'000, 'x')}; };
    EngineUpdater updater(github_->settings());
    const std::optional<UpdateError> error = failure(updater, newest(updater));
    QVERIFY(error);
    QCOMPARE(error->code, Code::TooLarge);
    QVERIFY(files().isEmpty());
}

void TestEngineUpdater::canBeCancelled_data()
{
    QTest::addColumn<int>("state");
    QTest::newRow("search") << int(State::Checking);
    QTest::newRow("download") << int(State::Downloading);
    QTest::newRow("unpacking") << int(State::Verifying);
    QTest::newRow("trial") << int(State::Testing);
}

void TestEngineUpdater::canBeCancelled()
{
    QFETCH(int, state);
    github_->addStockfish("20", "silent");
    if (state == int(State::Downloading))
        github_->storageAnswer = [&](const TestRequest &) { return TestResponse{.body = github_->archive.first(100), .stalls = true}; };
    EngineUpdater updater(github_->settings());
    QSignalSpy installed(&updater, &EngineUpdater::installed);
    QSignalSpy failed(&updater, &EngineUpdater::failed);
    QSignalSpy checked(&updater, &EngineUpdater::checked);
    Release release;
    if (state == int(State::Checking)) {
        updater.check();
    } else {
        release = newest(updater);
        checked.clear();
        bool wasReached = false;
        connect(&updater, &EngineUpdater::stateChanged, this, [&] {
            if (int(updater.state()) != state)
                return;
            wasReached = true;
            // Is over within milliseconds, so nobody could look often enough.
            if (state == int(State::Verifying))
                updater.cancel();
        });
        updater.install(release);
        QTRY_VERIFY(wasReached);
        disconnect(&updater, &EngineUpdater::stateChanged, this, nullptr);
        if (state == int(State::Downloading))
            QTRY_COMPARE(updater.downloadedBytes(release), 100);
        if (state == int(State::Testing) && childProcesses() >= 0)
            QTRY_COMPARE(childProcesses(), 1);
    }
    updater.cancel();
    QCOMPARE(updater.state(), State::Idle);
    QTest::qWait(50);
    QCOMPARE(installed.size() + failed.size() + checked.size(), 0);
    QVERIFY(installedEngineVersions().isEmpty());
    // Only what can be continued is left.
    QCOMPARE(files().size(), state == int(State::Checking) ? 0 : 1);

    if (state == int(State::Testing)) {
        // Complete, so nothing has to be downloaded again.
        const int downloads = github_->downloads();
        updater.install(release);
        QTRY_COMPARE(updater.state(), State::Testing);
        QCOMPARE(github_->downloads(), downloads);
        updater.cancel();
    }
}

void TestEngineUpdater::neverWaitsForTheThread_data()
{
    QTest::addColumn<bool>("appEnds");
    QTest::newRow("cancel") << false;
    QTest::newRow("end of the app") << true;
}

// Reading may take any time, for example from a disk in the network.
void TestEngineUpdater::neverWaitsForTheThread()
{
#ifdef Q_OS_UNIX
    QFETCH(bool, appEnds);
    github_->addStockfish("20");
    auto updater = std::make_unique<EngineUpdater>(github_->settings());
    const Release release = newest(*updater);
    const QString path = installedEnginesFolder() + "/download-" + QString::fromLatin1(release.sha256.toHex().first(16));
    // Whoever opens this waits until somebody opens it for writing.
    bool replaced = false;
    connect(updater.get(), &EngineUpdater::progressed, this, [&](qint64 bytes) {
        if (bytes == release.size && !std::exchange(replaced, true)) {
            QVERIFY(QFile::remove(path));
            QCOMPARE(mkfifo(QFile::encodeName(path).constData(), 0600), 0);
        }
    });
    updater->install(release);
    QTRY_COMPARE(updater->state(), State::Verifying);
    QTest::qWait(100);

    const auto letGoOn = [path] { ::close(::open(QFile::encodeName(path).constData(), O_WRONLY | O_NONBLOCK)); };
    // Otherwise this test would never end if the updater does wait.
    std::atomic_bool returned = false;
    std::thread rescue([&] {
        for (int i = 0; i < 40 && !returned; ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (!returned)
            letGoOn();
    });
    QElapsedTimer time;
    time.start();
    if (appEnds)
        updater.reset();
    else
        updater->cancel();
    const qint64 waited = time.elapsed();
    returned = true;
    rescue.join();
    QVERIFY2(waited < (appEnds ? 2000 : 200), QByteArray::number(waited));
    if (updater)
        QCOMPARE(updater->state(), State::Idle);

    // As soon as the thread goes on, it cleans up behind itself.
    letGoOn();
    QTRY_VERIFY(QDir(installedEnginesFolder()).entryList({"unpacked-*"}).isEmpty());
    QTest::qWait(50); // The thread object is deleted.
    if (updater) {
        QVERIFY(QFile::remove(path));
        QVERIFY(installs(*updater, release));
    }
#else
    QSKIP("Needs a named pipe");
#endif
}

void TestEngineUpdater::needsSpace()
{
    github_->addStockfish("20");
    UpdateSettings settings = github_->settings();
    QString asked;
    settings.freeBytes = [&](const QString &folder) {
        asked = folder;
        return github_->archive.size() * 2;
    };
    EngineUpdater updater(settings);
    const std::optional<UpdateError> error = failure(updater, newest(updater));
    QVERIFY(error);
    QCOMPARE(error->code, Code::NoSpace);
    QCOMPARE(asked, installedEnginesFolder());
    QCOMPARE(github_->downloads(), 0);
    QVERIFY(files().isEmpty());
}

void TestEngineUpdater::noticesAFullDisk()
{
#ifdef Q_OS_UNIX
    // The system refuses larger files, as if the disk was full. Once while downloading, once while unpacking.
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit before;
    QCOMPARE(getrlimit(RLIMIT_FSIZE, &before), 0);
    const auto restore = qScopeGuard([&before] { setrlimit(RLIMIT_FSIZE, &before); });

    QList<ArchiveEntry> entries = FakeGitHub::contents(fakeStockfish("20") + QByteArray(100'000, '#'));
    github_->addRelease("sf_20", {tarGz(entries)});
    EngineUpdater updater(github_->settings());
    const Release release = newest(updater);
    for (const rlim_t limit : {rlim_t(100), rlim_t(50'000)}) {
        const rlimit small{limit, before.rlim_max};
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &small), 0);
        const std::optional<UpdateError> error = failure(updater, release);
        setrlimit(RLIMIT_FSIZE, &before);
        QVERIFY(error);
        QCOMPARE(error->code, Code::CannotWrite);
        QVERIFY(installedEngineVersions().isEmpty());
    }
    // As soon as there is space again, it goes on.
    QVERIFY(installs(updater, release));
#else
    QSKIP("Needs a limit for the size of files");
#endif
}

void TestEngineUpdater::needsPermission()
{
    github_->addStockfish("20");
    EngineUpdater updater(github_->settings());
    const Release release = newest(updater);
    QVERIFY(QDir().mkpath(installedEnginesFolder()));
    QVERIFY(QFile::setPermissions(installedEnginesFolder(), QFile::ReadOwner | QFile::ExeOwner));
    const auto restore = qScopeGuard([] {
        QFile::setPermissions(installedEnginesFolder(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    });
    if (QFile(installedEnginesFolder() + "/try").open(QIODevice::WriteOnly))
        QSKIP("This user may write everywhere");
    const std::optional<UpdateError> error = failure(updater, release);
    QVERIFY(error);
    QCOMPARE(error->code, Code::CannotWrite);
}

void TestEngineUpdater::removesWhatFailsTheTrial_data()
{
    QFile engine(QStringLiteral(TEST_ENGINE));
    QVERIFY(engine.open(QIODevice::ReadOnly));
    QTest::addColumn<QByteArray>("program");
    QTest::newRow("other engine") << engine.readAll();
    QTest::newRow("other version") << fakeStockfish("21");
    QTest::newRow("not a program") << QByteArray("\x7f" "ELF nonsense");
    QTest::newRow("missing interpreter") << QByteArray("#!/does/not/exist\n");
    QTest::newRow("ends at once") << fakeStockfish("20", "exits-at-start");
    QTest::newRow("hangs at the start") << fakeStockfish("20", "silent");
    QTest::newRow("hangs while searching") << fakeStockfish("20", "hangs");
    QTest::newRow("crashes while searching") << fakeStockfish("20", "crashes");
    QTest::newRow("finds no move") << fakeStockfish("20", "no-move");
}

void TestEngineUpdater::removesWhatFailsTheTrial()
{
    QFETCH(QByteArray, program);
    github_->addRelease("sf_20", {tarGz(FakeGitHub::contents(program))});
    UpdateSettings settings = github_->settings();
    settings.trial = {.startTimeout = std::chrono::milliseconds(800), .replyTimeout = std::chrono::milliseconds(300)};
    EngineUpdater updater(settings);
    const Release release = newest(updater);
    const std::optional<UpdateError> error = failure(updater, release);
    QVERIFY(error);
    QCOMPARE(error->code, Code::TrialFailed);
    QVERIFY(!error->details.isEmpty());
    QVERIFY(files().isEmpty());
}

void TestEngineUpdater::removes()
{
    github_->addStockfish("20");
    EngineUpdater updater(github_->settings());
    QVERIFY(installs(updater, newest(updater)));
    QSignalSpy removed(&updater, &EngineUpdater::removed);
    for (const char *name : {"bundled", "..", "", "20/..", "lock"}) {
        updater.remove(name);
        QCOMPARE(updater.state(), State::Idle);
    }
    updater.remove("20");
    QCOMPARE(updater.state(), State::Removing);
    updater.cancel(); // has no effect
    QVERIFY(removed.wait());
    QCOMPARE(updater.state(), State::Idle);
    QVERIFY(files().isEmpty());
    QVERIFY(installedEngineVersions().isEmpty());

    // It is gone already, for example because of another window.
    updater.remove("20");
    QVERIFY(removed.wait());
}

void TestEngineUpdater::waitsUntilNothingUsesIt()
{
#ifdef Q_OS_WIN
    QSKIP("Uses permissions instead of a running program");
#endif
    github_->addStockfish("20");
    EngineUpdater updater(github_->settings());
    QVERIFY(installs(updater, newest(updater)));
    const QFile::Permissions all = QFile::permissions(installedEnginesFolder());
    const auto setWritable = [&](bool writable) {
        QVERIFY(QFile::setPermissions(installedEnginesFolder(), writable ? all : QFile::ReadOwner | QFile::ExeOwner));
    };
    const auto restore = qScopeGuard([&] { setWritable(true); });
    QSignalSpy removed(&updater, &EngineUpdater::removed);
    QSignalSpy removalFailed(&updater, &EngineUpdater::removalFailed);
    updater.remove("20");
    setWritable(false);
    if (QFile(installedEnginesFolder() + "/try").open(QIODevice::WriteOnly))
        QSKIP("This user may write everywhere");
    QTest::qWait(150);
    QCOMPARE(updater.state(), State::Removing);
    QVERIFY(removalFailed.wait(10'000));
    QCOMPARE(updater.state(), State::Idle);
    QCOMPARE(installedEngineVersions(), QStringList{"20"});

    setWritable(true);
    QVERIFY(QFile::remove(installedEnginesFolder() + "/lock")); // It could not be removed either.
    updater.remove("20");
    setWritable(false);
    QTest::qWait(150);
    setWritable(true);
    QVERIFY(removed.wait());
    QVERIFY(files().isEmpty());
}

void TestEngineUpdater::neverDeletesThroughLinks_data()
{
    QTest::addColumn<QString>("link"); // in the folder of the app
    QTest::addColumn<QString>("action");
    QTest::newRow("installation") << "20" << "install";
    QTest::newRow("installation, inside") << "20/own" << "install";
    QTest::newRow("removal") << "20" << "remove";
    QTest::newRow("removal, inside") << "20/own" << "remove";
    QTest::newRow("leftover") << "unpacked-0123456789ab" << "start";
    QTest::newRow("leftover, inside") << "removed-0123456789ab/own" << "start";
    QTest::newRow("download") << "download" << "install";
}

// Somebody may have put a link there, for example to another disk.
void TestEngineUpdater::neverDeletesThroughLinks()
{
#ifdef Q_OS_WIN
    QSKIP("Links need special rights");
#endif
    QFETCH(QString, link);
    QFETCH(QString, action);
    github_->addStockfish("20");
    EngineUpdater updater(github_->settings());
    const Release release = newest(updater);
    const QString own = home_->filePath("own");
    QVERIFY(QDir().mkpath(own + "/deep"));
    for (const char *name : {"/precious", "/deep/precious"}) {
        QFile file(own + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("precious");
    }
    QString target = own;
    if (link == "download") {
        link += '-' + QString::fromLatin1(release.sha256.toHex().first(16));
        target += "/precious";
    }
    const QString place = installedEnginesFolder() + '/' + link;
    QVERIFY(QDir().mkpath(QFileInfo(place).path()));
    QVERIFY(QFile::link(target, place));

    if (action == "install") {
        QVERIFY(installs(updater, release));
        QCOMPARE(files(), QStringList{"20"});
        QVERIFY(!QFileInfo(installedEnginesFolder() + "/20").isSymLink());
    } else if (action == "remove") {
        QSignalSpy removed(&updater, &EngineUpdater::removed);
        updater.remove("20");
        QVERIFY(removed.wait());
        QVERIFY(files().isEmpty());
    } else {
        const EngineUpdater restarted(github_->settings());
        QVERIFY(files().isEmpty());
    }
    for (const char *name : {"/precious", "/deep/precious"}) {
        QFile file(own + name);
        QVERIFY2(file.open(QIODevice::ReadOnly), name);
        QCOMPARE(file.readAll(), "precious");
    }
}

void TestEngineUpdater::onlyOneWindowChangesSomething()
{
    github_->addStockfish("20", "silent");
    EngineUpdater first(github_->settings());
    EngineUpdater second(github_->settings());
    const Release release = newest(first);
    first.install(release);
    QTRY_COMPARE(first.state(), State::Testing);
    const QStringList before = files();

    const std::optional<UpdateError> error = failure(second, release);
    QVERIFY(error);
    QCOMPARE(error->code, Code::Busy);
    QSignalSpy failed(&second, &EngineUpdater::failed);
    second.remove("19.1");
    QVERIFY(failed.wait());
    QCOMPARE(failed.constFirst().constFirst().value<UpdateError>().code, Code::Busy);
    // A third window that is just being opened does not clean up what the first one still needs.
    const EngineUpdater third(github_->settings());
    QCOMPARE(files(), before);
    QCOMPARE(first.state(), State::Testing);

    first.cancel();
    second.install(release);
    QTRY_COMPARE(second.state(), State::Testing);
}

void TestEngineUpdater::cleansUpAfterACrash()
{
    const QDir folder(installedEnginesFolder());
    for (const char *name : {"unpacked-0123456789ab", "removed-0123456789ab", "20", "something"})
        QVERIFY(folder.mkpath(name));
    QFile program(folder.filePath("unpacked-0123456789ab/stockfish"));
    QVERIFY(program.open(QIODevice::WriteOnly));
    const EngineUpdater updater(github_->settings());
    QCOMPARE(files(), QStringList({"20", "something"}));
}

void TestEngineUpdater::endsWithTheApp()
{
    github_->addStockfish("20", "silent");
    {
        EngineUpdater updater(github_->settings());
        updater.install(newest(updater));
        QTRY_COMPARE(updater.state(), State::Testing);
    }
    // At once, because nothing would end the program later.
    QVERIFY(childProcesses() <= 0);
    QCOMPARE(files().size(), 1); // the download
}

void TestEngineUpdater::listsInstalledVersions()
{
    const QDir folder(installedEnginesFolder());
    const auto add = [&](const QString &name, QFile::Permissions permissions) {
        QVERIFY(folder.mkpath(name));
        QFile program(folder.filePath(name + '/' + engineProgramName()));
        QVERIFY(program.open(QIODevice::WriteOnly));
        program.setPermissions(permissions);
    };
    const QFile::Permissions executable = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner;
    for (const char *version : {"9", "20", "17.1", "100", "unpacked-1", "bundled"})
        add(version, executable);
    add("21", QFile::ReadOwner | QFile::WriteOwner);
    QVERIFY(folder.mkpath("22")); // without a program
    QCOMPARE(installedEngineVersions(), QStringList({"100", "20", "17.1", "9"}));

    const QList<EngineVariant> variants = engineVariants();
    QCOMPARE(variants.size(), 5);
    QCOMPARE(variants[0].id, "bundled");
    QVERIFY(isEngineVersion(variants[0].version));
    QCOMPARE(variants[1].id, "100");
    QCOMPARE(variants[1].version, "100");
}

void TestEngineUpdater::missingVersionFails()
{
    const std::unique_ptr<Engine> engine = createEngine("20");
    engine->start();
    QTRY_COMPARE(engine->state(), Engine::State::Failed);
    QCOMPARE(engine->error().code, EngineError::Code::ProgramMissing);
    QCOMPARE(engine->error().details, installedEngineProgram("20"));
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName("App");
    QCoreApplication::setApplicationVersion("1.2.3");
    TestEngineUpdater test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_engine_updater.moc"
