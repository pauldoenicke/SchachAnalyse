// SPDX-License-Identifier: GPL-3.0-or-later
#include "../analysis/child_processes.h"
#include "stockfish_setup.h"
#include "stockfish/update_error_text.h"

#include <QFontMetricsF>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>

namespace {

const QString kGame = QStringLiteral("1. e4 e5 2. a3 h5 3. a4 h4 1-0");

using Versions = StockfishVersions;

} // namespace

// New versions of Stockfish in the real window: search, installation, choice, removal, and what happens when something
// goes wrong. GitHub is a server on this computer.
class TestStockfishVersions : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void asksOnceBeforeLookingAutomatically();
    void looksAtMostOnceADay();
    void quietSearchDoesNotDisturb();
    void quietSearchKeepsButtonsAndMessages();
    void actionsReplaceAQuietSearch();
    void ignoresADamagedOffer();
    void offersOnlyNewerVersions_data();
    void offersOnlyNewerVersions();
    void remembersTheOffer();
    void asksBeforeTheDownload();
    void installsAndSwitches();
    void continuesACancelledDownload();
    void explainsProblems_data();
    void explainsProblems();
    void everyErrorHasAText();
    void staysAfterARestart();
    void removesVersions();
    void removalKeepsResults();
    void removalInTheMiddleOfAnAnalysis();
    void fallsBackIfAVersionBreaks_data();
    void fallsBackIfAVersionBreaks();
    void fallsBackLater();
    void noticesAMissingVersion();
    void bundledVersionHasNoFallback();
    void lockEndsEverything_data();
    void lockEndsEverything();
    void lockForbidsEverything();
    void leadsThereAndBack();
    void linksToSourceAndLicense();
    void everythingFits_data();
    void everythingFits();

private:
    void open(const QSize &size = {1360, 860})
    {
        app_.reset(); // The settings belong to one window at a time.
        app_ = std::make_unique<StockfishWindow>(*github_, [this] { return QStringList(mode_); });
        QVERIFY(app_->open(size));
    }
    // With a version that can be installed
    void offer(const QString &mode = {})
    {
        github_->addStockfish("20", mode);
        app_->showPage();
        QVERIFY(app_->press("Jetzt suchen"));
        QVERIFY(app_->waitFor(Versions::Idle));
        QCOMPARE(app_->versions()->offered(), "20");
    }
    void install()
    {
        QVERIFY(app_->press("Stockfish 20 laden …"));
        QVERIFY(app_->press("Laden"));
    }
    void analyze()
    {
        app_->load(kGame);
        app_->analysis()->start();
        QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->state() == GameAnalysis::Finished; }));
    }
    int searches() const
    {
        return static_cast<int>(github_->site.paths().filter("/repos/").size());
    }

    QString mode_; // of the bundled engine
    std::unique_ptr<FakeGitHub> github_;
    std::unique_ptr<StockfishWindow> app_;
};

void TestStockfishVersions::init()
{
    mode_.clear();
    QSettings().clear();
    QDir(installedEnginesFolder()).removeRecursively();
    // Otherwise everything is known and no engine has to start.
    QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)).removeRecursively();
    github_ = std::make_unique<FakeGitHub>();
    open();
}

void TestStockfishVersions::cleanup()
{
    if (app_)
        QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
    app_.reset();
    QVERIFY(childProcesses() <= 0);
}

void TestStockfishVersions::asksOnceBeforeLookingAutomatically()
{
    const QString question = "Soll SchachAnalyse einmal am Tag nach neuen Versionen suchen?";
    github_->addStockfish("20");
    QVERIFY(app_->versions()->asksForChecks());
    app_->versions()->checkIfDue();
    app_->showPage();
    QVERIFY(app_->itemWithText(question));
    QVERIFY(!app_->itemWithText("Täglich nach neuen Versionen suchen"));
    QVERIFY(app_->press("Nein"));
    QVERIFY(!app_->itemWithText(question));
    QVERIFY(app_->itemWithText("Täglich nach neuen Versionen suchen"));
    app_->versions()->checkIfDue();
    QTest::qWait(50);
    QCOMPARE(searches(), 0);

    open();
    app_->showPage();
    QVERIFY(!app_->itemWithText(question));
    QVERIFY(!app_->versions()->checksDaily());
    // Whoever agrees later sees the result at once.
    QVERIFY(app_->press("Täglich nach neuen Versionen suchen"));
    QVERIFY(app_->versions()->checksDaily());
    QCOMPARE(app_->versions()->state(), Versions::Checking);
    QVERIFY(app_->waitFor(Versions::Idle));
    QCOMPARE(searches(), 1);
    QVERIFY(app_->itemWithText("Stockfish 20 ist verfügbar."));
}

void TestStockfishVersions::looksAtMostOnceADay()
{
    app_->showPage();
    QVERIFY(app_->press("Ja, täglich"));
    github_->addStockfish("19");
    QVERIFY(app_->waitFor(Versions::Idle));
    QCOMPARE(searches(), 1);
    const auto isLooking = [&] {
        const int before = searches();
        app_->versions()->checkIfDue();
        QTest::qWait(50);
        AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); });
        return searches() > before;
    };
    QVERIFY(!isLooking());
    // Also not after a restart
    const auto restartAfter = [&](qint64 seconds) {
        app_.reset();
        QSettings().setValue("stockfish/lastCheck", QDateTime::currentDateTimeUtc().addSecs(-seconds));
        open();
    };
    restartAfter(23 * 3600);
    QVERIFY(!isLooking());
    restartAfter(25 * 3600);
    QVERIFY(isLooking());
    QVERIFY(!isLooking());
    restartAfter(-1000 * 3600); // The clock was wrong.
    QVERIFY(isLooking());

    // Without a connection, GitHub was not asked, so the next hour tries again.
    restartAfter(25 * 3600);
    github_->site.stop();
    QVERIFY(!isLooking());
    github_->site.start();
    QVERIFY(isLooking());
    // An answer that is no use counts.
    restartAfter(25 * 3600);
    github_->listAnswer = TestResponse{.status = 500};
    QVERIFY(isLooking());
    QVERIFY(!isLooking());
}

void TestStockfishVersions::quietSearchDoesNotDisturb()
{
    QSettings().setValue("stockfish/checksDaily", true);
    open();
    github_->listAnswer = TestResponse{.status = 500};
    app_->showPage();
    app_->versions()->checkIfDue();
    QVERIFY(app_->versions()->isBusy());
    QCOMPARE(app_->versions()->state(), Versions::Idle);
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    QCOMPARE(app_->versions()->state(), Versions::Idle);

    // As soon as somebody asks for it, the result is shown.
    app_.reset();
    QSettings().remove("stockfish/lastCheck");
    open();
    app_->showPage();
    app_->versions()->checkIfDue();
    app_->versions()->check();
    QCOMPARE(app_->versions()->state(), Versions::Checking);
    QVERIFY(app_->waitFor(Versions::Failed));

    // What it finds is mentioned in the settings.
    github_->listAnswer.reset();
    github_->addStockfish("20");
    app_.reset();
    QSettings().remove("stockfish/lastCheck");
    open();
    app_->window()->setProperty("view", "analysisSettings");
    app_->window()->grabWindow();
    QVERIFY(!app_->itemWithText("Stockfish 20 ist verfügbar."));
    app_->versions()->checkIfDue();
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->offered().isEmpty(); }));
    app_->window()->grabWindow();
    QVERIFY(app_->itemWithText("Stockfish 20 ist verfügbar."));

    // If it is cancelled, the next failure is reported nevertheless.
    app_.reset();
    QSettings().remove("stockfish/lastCheck");
    open();
    app_->versions()->checkIfDue();
    app_->versions()->cancel();
    github_->downloadAnswer = TestResponse{.status = 500};
    app_->versions()->install();
    QVERIFY(app_->waitFor(Versions::Failed));
}

void TestStockfishVersions::quietSearchKeepsButtonsAndMessages()
{
    const auto quietly = [&] {
        app_->versions()->checkIfDue();
        QVERIFY(app_->versions()->isBusy());
        app_->window()->grabWindow();
        // Nobody has asked for it, so there is nothing to see.
        QVERIFY(app_->itemWithText("Jetzt suchen"));
        QVERIFY(!app_->itemWithText("Abbrechen"));
        QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
        app_->window()->grabWindow();
        QVERIFY(app_->itemWithText("Jetzt suchen"));
        QVERIFY(!app_->itemWithText("Abbrechen"));
    };
    const auto restart = [&] {
        app_.reset();
        QSettings().setValue("stockfish/checksDaily", true);
        QSettings().remove("stockfish/lastCheck");
        open();
        app_->showPage();
    };
    // A new version that cannot be installed
    for (const FakeGitHub::Asset &asset : {FakeGitHub::Asset{"x", {}, -1, "stockfish-renamed.zip"}, FakeGitHub::Asset{"x", ""}}) {
        github_->releases = {};
        github_->addRelease("sf_20", asset);
        restart();
        const QString before = app_->versions()->text();
        quietly();
        QVERIFY(!app_->versions()->lastCheckText().isEmpty());
        QCOMPARE(app_->versions()->offered(), "");
        QCOMPARE(app_->versions()->state(), Versions::Idle);
        QVERIFY(!before.isEmpty() && !app_->versions()->text().isEmpty());
    }

    // The message about a failed installation stays, whatever the search finds out.
    github_->releases = {};
    github_->addStockfish("20");
    github_->downloadAnswer = TestResponse{.status = 500};
    app_->versions()->check();
    QVERIFY(app_->waitFor(Versions::Idle));
    for (const bool fails : {true, false}) {
        restart();
        app_->versions()->install();
        QVERIFY(app_->waitFor(Versions::Failed));
        const QString message = app_->versions()->text();
        QVERIFY(!message.isEmpty());
        github_->listAnswer.reset();
        if (fails)
            github_->listAnswer = TestResponse{.status = 500};
        quietly();
        QCOMPARE(app_->versions()->state(), Versions::Failed);
        QCOMPARE(app_->versions()->text(), message);
        QVERIFY(app_->itemWithText(message));
    }
    // A failed search is over once another one succeeds.
    restart();
    github_->site.stop();
    app_->versions()->check();
    QVERIFY(app_->waitFor(Versions::Failed));
    github_->site.start();
    quietly();
    QCOMPARE(app_->versions()->state(), Versions::Idle);
}

void TestStockfishVersions::actionsReplaceAQuietSearch()
{
    offer();
    QSettings().setValue("stockfish/checksDaily", true);
    QSettings().remove("stockfish/lastCheck");
    open();
    app_->showPage();
    github_->listAnswer = TestResponse{.hangs = true};
    // It begins while the user is still reading the question.
    QVERIFY(app_->press("Stockfish 20 laden …"));
    app_->versions()->checkIfDue();
    QVERIFY(app_->versions()->isBusy());
    QVERIFY(app_->press("Laden"));
    QVERIFY(app_->waitFor(Versions::Installed));
    QCOMPARE(app_->settings()->engine(), "20");

    app_->settings()->setEngine("bundled");
    app_.reset();
    QSettings().remove("stockfish/lastCheck");
    open();
    app_->showPage();
    QVERIFY(app_->press("Entfernen …"));
    app_->versions()->checkIfDue();
    QVERIFY(app_->versions()->isBusy());
    QVERIFY(app_->press("Entfernen"));
    QVERIFY(AppWindow::waitUntil([] { return installedEngineVersions().isEmpty(); }));
}

void TestStockfishVersions::ignoresADamagedOffer()
{
    const QString sum(64, 'a');
    for (const QStringList &offer : {QStringList{"20", "81000000", "abcd"}, QStringList{"20", "81000000", ""}, QStringList{"20", "0", sum},
                                     QStringList{"20", "-5", sum}, QStringList{"../20", "81000000", sum}, QStringList{"20"}}) {
        app_.reset();
        QSettings().setValue("stockfish/offer", offer);
        open();
        QCOMPARE(app_->versions()->offered(), "");
    }
    app_.reset();
    QSettings().setValue("stockfish/offer", QStringList{"20", "81000000", sum});
    open();
    QCOMPARE(app_->versions()->offered(), "20");
}

void TestStockfishVersions::offersOnlyNewerVersions_data()
{
    QTest::addColumn<QString>("tag");
    QTest::addColumn<bool>("preview");
    QTest::addColumn<QString>("offered");
    QTest::newRow("newer") << "sf_20" << false << "20";
    QTest::newRow("small update") << "sf_19.1" << false << "19.1";
    QTest::newRow("same") << "sf_19" << false << "";
    QTest::newRow("older") << "sf_18" << false << "";
    QTest::newRow("preview") << "sf_20" << true << "";
}

void TestStockfishVersions::offersOnlyNewerVersions()
{
    QFETCH(QString, tag);
    QFETCH(bool, preview);
    QFETCH(QString, offered);
    github_->addRelease("sf_17", {"x"});
    github_->addRelease(tag, {"x"}, preview);
    app_->showPage();
    QVERIFY(app_->press("Jetzt suchen"));
    QVERIFY(app_->waitFor(Versions::Idle));
    QCOMPARE(app_->versions()->offered(), offered);
    QCOMPARE(app_->itemWithText("Du hast die neueste Version.") != nullptr, offered.isEmpty());
    QVERIFY(app_->versions()->lastCheckText().contains(QString::number(QDate::currentDate().year())));
}

void TestStockfishVersions::remembersTheOffer()
{
    offer();
    open();
    QCOMPARE(app_->versions()->offered(), "20");
    app_->showPage();
    install();
    QVERIFY(app_->waitFor(Versions::Installed));
    QCOMPARE(searches(), 1);
    open();
    QCOMPARE(app_->versions()->offered(), "");
}

void TestStockfishVersions::asksBeforeTheDownload()
{
    offer();
    QVERIFY(app_->press("Stockfish 20 laden …"));
    QVERIFY(app_->itemWithText("Stockfish 20 laden?"));
    QCOMPARE(app_->versions()->offeredNews().toString(), "https://github.com/official-stockfish/Stockfish/releases/tag/sf_20");
    QVERIFY(app_->itemWithText("Neuerungen ansehen"));
    // "Abbrechen" has the focus, so nothing is downloaded by accident. No shortcut works behind the question.
    QTest::keyClick(app_->window(), Qt::Key_A);
    QCOMPARE(app_->analysis()->state(), GameAnalysis::Idle);
    QTest::keyClick(app_->window(), Qt::Key_Space);
    QVERIFY(AppWindow::waitUntil([&] { return !app_->itemWithText("Stockfish 20 laden?"); }));
    QVERIFY(app_->press("Stockfish 20 laden …"));
    QTest::keyClick(app_->window(), Qt::Key_Escape);
    QVERIFY(AppWindow::waitUntil([&] { return !app_->itemWithText("Stockfish 20 laden?"); }));
    QCOMPARE(app_->window()->property("view").toString(), "stockfish");
    QVERIFY(!app_->versions()->isBusy());
    QCOMPARE(github_->downloads(), 0);
}

void TestStockfishVersions::installsAndSwitches()
{
    analyze();
    offer();
    QCOMPARE(app_->settings()->engines().size(), 1);
    install();
    QVERIFY(app_->waitFor(Versions::Installed));
    QVERIFY(app_->itemWithText("Stockfish 20 ist installiert und wird jetzt verwendet."));
    QCOMPARE(app_->settings()->engine(), "20");
    QCOMPARE(app_->versions()->offered(), "");
    // The results stay until the user wants new ones.
    QCOMPARE(app_->analysis()->state(), GameAnalysis::Finished);
    QVERIFY(app_->analysis()->isOutdated());
    QVERIFY(app_->press("Neu analysieren"));
    QCOMPARE(app_->analysis()->state(), GameAnalysis::Running);
    QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->state() == GameAnalysis::Finished; }));
    QVERIFY(!app_->analysis()->isOutdated());

    // The choice is also in the settings of the analysis.
    const QList<EngineChoice> choices = app_->settings()->engines();
    QCOMPARE(choices.size(), 2);
    QCOMPARE(choices[0].text, "Stockfish 19, mitgeliefert");
    QCOMPARE(choices[1].text, "Stockfish 20");
    app_->window()->setProperty("view", "analysisSettings");
    app_->window()->grabWindow();
    QVERIFY(app_->press("Stockfish 19, mitgeliefert"));
    QCOMPARE(app_->settings()->engine(), "bundled");
    app_->showPage();
    QVERIFY(!app_->itemWithText("Stockfish 20 ist installiert und wird jetzt verwendet."));
}

void TestStockfishVersions::continuesACancelledDownload()
{
    offer();
    // Large enough for whole megabytes
    github_->releases = {};
    QList<ArchiveEntry> entries = FakeGitHub::contents(fakeStockfish("20") + QByteArray(1, '\n'));
    QByteArray noise(4'000'000, 0);
    quint32 random = 1;
    for (char &byte : noise)
        byte = static_cast<char>((random = random * 1664525 + 1013904223) >> 16);
    entries.append({"stockfish/src/network", noise});
    github_->addRelease("sf_20", {tarGz(entries)});
    app_->versions()->check();
    QVERIFY(app_->waitFor(Versions::Idle));
    github_->storageAnswer = [&](const TestRequest &) { return TestResponse{.body = github_->archive.first(2'000'000), .stalls = true}; };
    install();
    // The text is rounded, so it already says that before everything has arrived.
    const double half = 2'000'000.0 / static_cast<double>(github_->archive.size());
    QVERIFY(AppWindow::waitUntil([&] { return qFuzzyCompare(app_->versions()->progress(), half); }));
    QCOMPARE(app_->versions()->text(), "Stockfish 20 wird geladen, 2 von 4 MB.");
    app_->window()->grabWindow();
    QVERIFY(app_->item("ProgressLine"));
    QVERIFY(app_->press("Abbrechen"));
    QCOMPARE(app_->versions()->state(), Versions::Idle);
    QVERIFY(app_->itemWithText("Stockfish 20 ist verfügbar. 2 MB von 4 MB sind schon geladen."));
    QCOMPARE(app_->settings()->engine(), "bundled");

    open();
    app_->showPage();
    github_->storageAnswer = {};
    QVERIFY(app_->press("Download von Stockfish 20 fortsetzen …"));
    QVERIFY(app_->press("Laden"));
    QVERIFY(app_->waitFor(Versions::Installed));
    QCOMPARE(github_->storage.requests.constLast().headers.value("range"), "bytes=2000000-");
}

void TestStockfishVersions::explainsProblems_data()
{
    QTest::addColumn<QString>("problem");
    QTest::addColumn<QString>("words");
    QTest::newRow("offline") << "offline" << "Prüfe die Internetverbindung";
    QTest::newRow("limit") << "limit" << "keine weiteren Anfragen";
    QTest::newRow("no checksum") << "no checksum" << "keine Prüfsumme";
    QTest::newRow("no file") << "no file" << "ohne eine passende Datei";
    QTest::newRow("wrong checksum") << "wrong checksum" << "stimmt nicht mit der Prüfsumme";
    QTest::newRow("foreign server") << "foreign server" << "fremden Adresse";
    QTest::newRow("no space") << "no space" << "nicht genug Speicherplatz";
    QTest::newRow("trial") << "trial" << "Probelauf";
}

void TestStockfishVersions::explainsProblems()
{
    QFETCH(QString, problem);
    QFETCH(QString, words);
    const QByteArray archive = tarGz(FakeGitHub::contents(fakeStockfish("20", problem == "trial" ? "exits-at-start" : "")));
    FakeGitHub::Asset asset{archive};
    if (problem == "no checksum")
        asset.digest = "";
    else if (problem == "wrong checksum")
        asset.digest = "sha256:" + QString(64, 'a');
    else if (problem == "no file")
        asset.name = "stockfish-renamed.tar.gz";
    github_->addRelease("sf_20", asset);
    if (problem == "offline")
        github_->site.stop();
    if (problem == "limit")
        github_->listAnswer = TestResponse{.status = 403, .headers = {"X-RateLimit-Remaining: 0"}};
    if (problem == "foreign server")
        github_->downloadAnswer = TestResponse{.status = 302, .headers = {"Location: http://127.0.0.1:1/"}};
    if (problem == "no space") {
        UpdateSettings settings = github_->settings();
        settings.freeBytes = [](const QString &) { return 0; };
        app_->versions()->setSource(settings);
    }

    app_->showPage();
    QVERIFY(app_->press("Jetzt suchen"));
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    app_->window()->grabWindow();
    if (app_->versions()->state() != Versions::Failed)
        install();
    QVERIFY(app_->waitFor(Versions::Failed));
    QVERIFY2(app_->versions()->text().contains(words), qPrintable(app_->versions()->text()));
    QVERIFY(app_->itemWithText(app_->versions()->text()));
    // The bundled version is still there, and the next attempt is possible.
    QCOMPARE(app_->settings()->engine(), "bundled");
    QCOMPARE(app_->settings()->engines().size(), 1);
    QVERIFY(installedEngineVersions().isEmpty());
    QVERIFY(app_->itemWithText("Jetzt suchen"));
}

void TestStockfishVersions::everyErrorHasAText()
{
    QSet<QString> texts;
    for (int code = 0; code <= int(UpdateError::Code::Busy); ++code) {
        const QString text = updateErrorText({static_cast<UpdateError::Code>(code)}, "20");
        QVERIFY2(text.size() > 20 && !text.contains('%'), qPrintable(text));
        texts << text;
    }
    QCOMPARE(texts.size(), int(UpdateError::Code::Busy) + 1);
    const QDateTime time(QDate(2030, 1, 2), QTime(14, 34, 10));
    QVERIFY(updateErrorText({UpdateError::Code::RateLimited, {}, time}, {}).contains("ab 14:35 Uhr"));
}

void TestStockfishVersions::staysAfterARestart()
{
    offer();
    install();
    QVERIFY(app_->waitFor(Versions::Installed));
    open();
    QCOMPARE(app_->settings()->engine(), "20");
    QCOMPARE(app_->settings()->notice(), "");
    QCOMPARE(app_->versions()->versions().size(), 2);
    analyze();
    QCOMPARE(app_->analysis()->errorText(), "");
}

void TestStockfishVersions::removesVersions()
{
    addInstalledVersion("20", fakeStockfish("20"));
    addInstalledVersion("21", fakeStockfish("21"));
    open();
    app_->settings()->setEngine("20");
    app_->showPage();
    const auto rows = [&] { return app_->versions()->versions().size(); };
    QCOMPARE(rows(), 3);

    // Neither the bundled version nor the chosen one
    app_->versions()->remove("bundled");
    app_->versions()->remove("20");
    QVERIFY(!app_->versions()->isBusy());
    QVERIFY(app_->itemWithText("Diese Version wird verwendet. Zum Entfernen wähle erst eine andere."));

    // The only enabled button belongs to version 21. First it asks.
    QVERIFY(app_->press("Entfernen …"));
    QVERIFY(app_->itemWithText("Stockfish 21 entfernen?"));
    QVERIFY(app_->press("Abbrechen"));
    QCOMPARE(rows(), 3);
    QVERIFY(AppWindow::waitUntil([&] { return !app_->itemWithText("Stockfish 21 entfernen?"); }));
    QVERIFY(app_->press("Entfernen …"));
    QVERIFY(app_->press("Entfernen"));
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    QCOMPARE(rows(), 2);
    QCOMPARE(installedEngineVersions(), QStringList{"20"});
    QCOMPARE(app_->settings()->engine(), "20");

    app_->settings()->setEngine("bundled");
    app_->versions()->remove("20");
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    QCOMPARE(rows(), 1);
    QCOMPARE(app_->settings()->notice(), "");
}

void TestStockfishVersions::removalKeepsResults()
{
    addInstalledVersion("20", fakeStockfish("20"));
    open();
    app_->settings()->setEngine("20");
    analyze();
    const int evaluated = app_->analysis()->evaluatedCount();
    app_->settings()->setEngine("bundled");
    app_->versions()->remove("20");
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    QCOMPARE(app_->analysis()->state(), GameAnalysis::Finished);
    QCOMPARE(app_->analysis()->evaluatedCount(), evaluated);
    QVERIFY(app_->analysis()->isOutdated());

    // The board gets the chosen version, and the removed one does not start again.
    app_->session()->goTo(app_->analysis()->moves()->at(1).node);
    app_->session()->exploreLine({"g8f6"});
    QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->position().complete; }));
    QCOMPARE(app_->analysis()->errorText(), "");
    app_->analysis()->start();
    QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->state() == GameAnalysis::Finished; }));
    QVERIFY(!app_->analysis()->isOutdated());
}

void TestStockfishVersions::removalInTheMiddleOfAnAnalysis()
{
    addInstalledVersion("20", fakeStockfish("20", "ignores-time"));
    open();
    app_->settings()->setEngine("20");
    app_->load(kGame);
    app_->analysis()->start();
    if (childProcesses() >= 0)
        QVERIFY(AppWindow::waitUntil([] { return childProcesses() > 0; }));
    app_->analysis()->pause();
    app_->settings()->setEngine("bundled");
    // Nothing of the bundled version may be added to the results of the removed one, so everything begins again.
    app_->versions()->remove("20");
    QCOMPARE(app_->analysis()->state(), GameAnalysis::Idle);
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    QVERIFY(installedEngineVersions().isEmpty());
    analyze();
}

void TestStockfishVersions::fallsBackIfAVersionBreaks_data()
{
    QTest::addColumn<QByteArray>("program");
    QTest::newRow("missing") << QByteArray();
    QTest::newRow("cannot be started") << QByteArray("#!/does/not/exist\n");
    QTest::newRow("ends at once") << fakeStockfish("20", "exits-at-start");
}

void TestStockfishVersions::fallsBackIfAVersionBreaks()
{
    QFETCH(QByteArray, program);
    addInstalledVersion("20", program);
    open();
    app_->settings()->setEngine("20");
    if (program.isEmpty())
        QVERIFY(QFile::remove(installedEngineProgram("20")));
    analyze();
    QCOMPARE(app_->settings()->engine(), "bundled");
    QVERIFY(!app_->analysis()->isOutdated());
    app_->window()->grabWindow();
    const QString notice = app_->settings()->notice();
    QVERIFY(notice.startsWith("Stockfish 20 lässt sich nicht mehr starten. SchachAnalyse verwendet jetzt das mitgelieferte Stockfish 19."));
    QVERIFY(app_->itemWithText(notice));
    QVERIFY(app_->press("Meldung schließen"));
    QVERIFY(!app_->itemWithText(notice));
    open();
    QCOMPARE(app_->settings()->engine(), "bundled");
}

void TestStockfishVersions::fallsBackLater()
{
    // Works, crashes in its second search and is no longer there after that.
    const QByteArray vanishing = fakeStockfish("20", "crashes-later").replace("exec", "rm \"$0\"\nexec");
    addInstalledVersion("20", vanishing);
    open();
    app_->settings()->setEngine("20");
    analyze();
    QCOMPARE(app_->settings()->engine(), "bundled");
    QVERIFY(!app_->settings()->notice().isEmpty());
    QVERIFY(!app_->analysis()->isOutdated());

    // After the end of an analysis, whose results are all known, so that only the board needs the engine
    addInstalledVersion("20", fakeStockfish("20"));
    open();
    app_->settings()->setEngine("20");
    analyze();
    addInstalledVersion("20", vanishing);
    open();
    analyze();
    const auto explore = [&](const char *move) {
        app_->session()->goTo(app_->analysis()->moves()->at(1).node);
        app_->session()->exploreLine({move});
        QCoreApplication::processEvents();
        QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->position().complete; }));
    };
    explore("g8f6");
    QCOMPARE(app_->settings()->engine(), "20");
    explore("b8c6");
    QCOMPARE(app_->settings()->engine(), "bundled");
    QCOMPARE(app_->analysis()->errorText(), "");
    // The results of the game stay as they are.
    QCOMPARE(app_->analysis()->state(), GameAnalysis::Finished);
    QVERIFY(app_->analysis()->isOutdated());

    // If the bundled one does not start either, the usual error appears.
    addInstalledVersion("21", fakeStockfish("21", "exits-at-start"));
    mode_ = "exits-at-start";
    open();
    app_->settings()->setEngine("21");
    app_->load(kGame);
    app_->analysis()->start();
    QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->state() == GameAnalysis::Failed; }));
    QCOMPARE(app_->settings()->engine(), "bundled");
}

void TestStockfishVersions::noticesAMissingVersion()
{
    addInstalledVersion("20", fakeStockfish("20"));
    open();
    app_->settings()->setEngine("20");
    app_.reset();
    QVERIFY(QDir(installedEnginesFolder()).removeRecursively());
    open();
    QCOMPARE(app_->settings()->engine(), "bundled");
    QVERIFY(app_->settings()->notice().startsWith("Stockfish 20 ist nicht mehr installiert."));
    // Only once
    open();
    QCOMPARE(app_->settings()->notice(), "");

    // Another window has removed it while this one is open.
    addInstalledVersion("20", fakeStockfish("20"));
    app_->showPage();
    QCOMPARE(app_->versions()->versions().size(), 2);
    app_->settings()->setEngine("20");
    QVERIFY(QDir(installedEnginesFolder()).removeRecursively());
    app_->window()->setProperty("view", "analysis");
    app_->showPage();
    QCOMPARE(app_->versions()->versions().size(), 1);
    QCOMPARE(app_->settings()->engine(), "bundled");
    QVERIFY(!app_->settings()->notice().isEmpty());
}

void TestStockfishVersions::bundledVersionHasNoFallback()
{
    addInstalledVersion("20", fakeStockfish("20"));
    mode_ = "exits-at-start";
    open();
    app_->load(kGame);
    app_->analysis()->start();
    QVERIFY(AppWindow::waitUntil([&] { return app_->analysis()->state() == GameAnalysis::Failed; }));
    QCOMPARE(app_->settings()->engine(), "bundled");
    QCOMPARE(app_->settings()->notice(), "");
}

void TestStockfishVersions::lockEndsEverything_data()
{
    QTest::addColumn<int>("state");
    QTest::newRow("search") << int(Versions::Checking);
    QTest::newRow("download") << int(Versions::Downloading);
    QTest::newRow("trial") << int(Versions::Testing);
}

void TestStockfishVersions::lockEndsEverything()
{
    QFETCH(int, state);
    offer("silent");
    if (state == Versions::Checking) {
        github_->listAnswer = TestResponse{.hangs = true};
        app_->versions()->check();
    } else {
        if (state == Versions::Downloading)
            github_->storageAnswer = [&](const TestRequest &) { return TestResponse{.body = github_->archive.first(100), .stalls = true}; };
        install();
    }
    QVERIFY(app_->waitFor(static_cast<Versions::State>(state)));

    app_->analysis()->setLocked(true);
    QVERIFY(!app_->versions()->isBusy());
    if (childProcesses() >= 0)
        QVERIFY(AppWindow::waitUntil([] { return childProcesses() == 0; }));
    // The page with the versions is gone as well.
    QCOMPARE(app_->window()->property("view").toString(), "analysis");
    QTest::qWait(50);
    QVERIFY(installedEngineVersions().isEmpty());
    QCOMPARE(app_->settings()->engine(), "bundled");

    // Afterwards it goes on where the user left it.
    app_->analysis()->setLocked(false);
    QCOMPARE(app_->versions()->offered(), "20");
}

void TestStockfishVersions::lockForbidsEverything()
{
    addInstalledVersion("19.1", fakeStockfish("19.1"));
    open();
    offer();
    app_->versions()->setChecksDaily(true);
    QVERIFY(AppWindow::waitUntil([&] { return !app_->versions()->isBusy(); }));
    const int before = searches();
    QSettings().remove("stockfish/lastCheck");

    app_->analysis()->setLocked(true);
    app_->versions()->check();
    app_->versions()->checkIfDue();
    app_->versions()->install();
    app_->versions()->remove("19.1");
    QVERIFY(!app_->versions()->isBusy());
    app_->settings()->setEngine("19.1");
    app_->settings()->reset();
    QCOMPARE(app_->settings()->engine(), "bundled");
    QTest::keyClick(app_->window(), Qt::Key_E, Qt::ControlModifier);
    QCOMPARE(app_->window()->property("view").toString(), "analysis");
    QTest::qWait(50);
    QCOMPARE(searches(), before);
    QCOMPARE(github_->downloads(), 0);
    QCOMPARE(installedEngineVersions(), QStringList{"19.1"});
    QVERIFY(childProcesses() <= 0);

    app_->analysis()->setLocked(false);
    app_->settings()->setEngine("19.1");
    QCOMPARE(app_->settings()->engine(), "19.1");
}

void TestStockfishVersions::leadsThereAndBack()
{
    const auto view = [&] { return app_->window()->property("view").toString(); };
    QTest::keyClick(app_->window(), Qt::Key_E, Qt::ControlModifier);
    QCOMPARE(view(), "stockfish");
    QTest::keyClick(app_->window(), Qt::Key_Escape);
    QCOMPARE(view(), "analysisSettings");
    app_->window()->grabWindow();
    QVERIFY(app_->press("Stockfish-Versionen …"));
    QCOMPARE(view(), "stockfish");
    app_->window()->grabWindow();
    QVERIFY(app_->press("Zurück zu den Einstellungen"));
    QCOMPARE(view(), "analysisSettings");
    QTest::keyClick(app_->window(), Qt::Key_Escape);
    QCOMPARE(view(), "analysis");
}

void TestStockfishVersions::linksToSourceAndLicense()
{
    addInstalledVersion("20", fakeStockfish("20"));
    open();
    const QList<StockfishVersion> versions = app_->versions()->versions();
    QCOMPARE(versions.size(), 2);
    QVERIFY(versions[0].bundled);
    QCOMPARE(versions[0].source.toString(), "https://github.com/official-stockfish/Stockfish/tree/sf_19");
    QCOMPARE(versions[0].license.toString(), "https://github.com/official-stockfish/Stockfish/blob/sf_19/Copying.txt");
    QCOMPARE(versions[1].source.toString(), "https://github.com/official-stockfish/Stockfish/tree/sf_20");
    QVERIFY(QFileInfo::exists(versions[1].license.toLocalFile()));
}

void TestStockfishVersions::everythingFits_data()
{
    QTest::addColumn<QString>("state");
    for (const char *state : {"question", "available", "checking", "downloading", "testing", "installed", "failed", "confirmation", "removal"})
        QTest::newRow(state) << state;
}

void TestStockfishVersions::everythingFits()
{
    QFETCH(QString, state);
    addInstalledVersion("19.1.2", fakeStockfish("19.1.2"));
    open();
    if (state == "question") {
        app_->showPage();
    } else {
        app_->versions()->setChecksDaily(false);
        offer(state == "testing" ? "silent" : state == "failed" ? "exits-at-start" : "");
    }
    if (state == "checking") {
        github_->listAnswer = TestResponse{.hangs = true};
        app_->versions()->check();
    } else if (state == "downloading") {
        github_->storageAnswer = [&](const TestRequest &) { return TestResponse{.body = github_->archive.first(100), .stalls = true}; };
        install();
        QVERIFY(app_->waitFor(Versions::Downloading));
    } else if (state == "testing" || state == "installed" || state == "failed") {
        install();
        QVERIFY(app_->waitFor(state == "testing" ? Versions::Testing : state == "installed" ? Versions::Installed : Versions::Failed));
    } else if (state == "confirmation") {
        QVERIFY(app_->press("Stockfish 20 laden …"));
    } else if (state == "removal") {
        QVERIFY(app_->press("Entfernen …"));
    }

    // As in tst_layout: a bit wider than one of the widest fonts
    const QFont font = QGuiApplication::font();
    QFont wide = font;
    wide.setPixelSize(100);
    wide.setStretch(qRound(100 * 540 / QFontMetricsF(wide).horizontalAdvance(QStringLiteral("Aussehen"))));
    QGuiApplication::setFont(wide);
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    const bool asking = state == "confirmation" || state == "removal";
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : {QSize(1360, 860), QSize(1121, 768), QSize(1024, 768), QSize(981, 700), QSize(768, 1024), QSize(980, 768),
                                 QSize(375, 812), QSize(480, 640), QSize(360, 800), QSize(393, 852), QSize(412, 915), QSize(800, 360),
                                 QSize(852, 393), QSize(915, 412)}) {
            app_->resize(size);
            const QByteArray where = QStringLiteral(" at %1 x %2, %3 %").arg(size.width()).arg(size.height()).arg(textSize).toUtf8();
            QQuickItem *page = app_->item("StockfishPage");
            QVERIFY2(page, where);
            const double right = AppWindow::area(page).right();
            int texts = 0;
            QList<QQuickItem *> open{app_->window()->contentItem()};
            while (!open.isEmpty()) {
                QQuickItem *item = open.takeLast();
                if (!item->isVisible())
                    continue;
                open += item->childItems();
                const QString text = item->property("text").toString();
                if (text.isEmpty())
                    continue;
                ++texts;
                const QRectF area = AppWindow::area(item);
                QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1, text.toUtf8() + where);
                if (page->isAncestorOf(item))
                    QVERIFY2(area.right() <= right + 1, text.toUtf8() + where);
                const QVariant contentWidth = item->property("contentWidth");
                if (contentWidth.isValid())
                    QVERIFY2(contentWidth.toDouble() <= item->width() + 1, text.toUtf8() + where);
                const QVariant contentHeight = item->property("contentHeight");
                if (contentHeight.isValid() && page->isAncestorOf(item))
                    QVERIFY2(contentHeight.toDouble() <= item->height() + 1, text.toUtf8() + where);
                if (QByteArray(item->metaObject()->className()).startsWith("AppButton") && page->isAncestorOf(item))
                    QVERIFY2(item->height() >= 44 && item->width() >= 44, text.toUtf8() + where);
            }
            QVERIFY2(texts > 10, where);
            if (asking) {
                QQuickItem *question = app_->itemWithText(state == "removal" ? "Stockfish 19.1.2 entfernen?" : "Stockfish 20 laden?");
                QVERIFY2(question, where);
                QVERIFY2(QRectF({}, QSizeF(size)).contains(AppWindow::area(question)), where);
            }
        }
    }
}

int main(int argc, char **argv)
{
    return runAppTest<TestStockfishVersions>(argc, argv);
}
#include "tst_stockfish_versions.moc"
