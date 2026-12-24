// SPDX-License-Identifier: GPL-3.0-or-later
#include "stockfish_screenshots.h"

#include "album.h"
#include "stockfish/stockfish_setup.h"

namespace {

const QList<QSize> kSizes{{1360, 860}, {1024, 768}, {768, 1024}, {480, 640}};
constexpr qint64 kRealSize = 81'388'977;

class StockfishAlbum
{
public:
    explicit StockfishAlbum(const QString &folder) : album_(folder, AppWindow::withoutInternet(), engineWithUpdates())
    {
        versions()->setSource(github_.settings());
        app().loadExample();
    }

    AppWindow &app() { return album_.app(); }
    FakeGitHub &github() { return github_; }
    StockfishVersions *versions() { return app().singleton<StockfishVersions>("StockfishVersions"); }

    // In light and dark, the smallest window also with large text
    void save(const QString &state, const QString &view = QStringLiteral("stockfish"))
    {
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            for (const int textSize : {100, 200}) {
                for (const QSize &size : textSize == 200 ? QList<QSize>{kSizes.first(), kSizes.last()} : kSizes) {
                    album_.setLook(mode, textSize);
                    album_.save(QStringLiteral("stockfish-%1%2-%3x%4-%5").arg(state, textSize == 200 ? QStringLiteral("-text200") : QString())
                                    .arg(size.width()).arg(size.height()).arg(QLatin1String(look)), size, view);
                }
            }
        }
        album_.setLook(Appearance::Light);
    }
    void saveQuestion(const QString &state, const QString &button)
    {
        press(button);
        save(state);
        QTest::keyClick(app().window(), Qt::Key_Escape);
    }
    void press(const QString &text)
    {
        QQuickItem *button = app().itemWithText(text);
        if (!button)
            qFatal("No button %s", qPrintable(text));
        button->forceActiveFocus(Qt::OtherFocusReason);
        QTest::keyClick(app().window(), Qt::Key_Space);
        app().window()->grabWindow();
    }
    void waitFor(StockfishVersions::State state)
    {
        if (!AppWindow::waitUntil([&] { return versions()->state() == state; }))
            qFatal("State %d is not reached: %s", state, qPrintable(versions()->text()));
    }
    // What GitHub knows, with a file as large as the real one
    void release(const QString &version, const QString &mode = {}, bool real = true)
    {
        github_.releases = {};
        FakeGitHub::Asset asset{tarGz(FakeGitHub::contents(fakeStockfish(version, mode)))};
        if (real)
            asset.size = kRealSize;
        github_.addRelease(QStringLiteral("sf_") + version, asset);
        check();
        waitFor(StockfishVersions::Idle);
    }
    void check()
    {
        app().window()->setProperty("view", "stockfish");
        app().window()->grabWindow();
        versions()->check();
    }
    void install(StockfishVersions::State result)
    {
        versions()->install();
        waitFor(result);
    }

private:
    FakeGitHub github_;
    Album album_;
};

} // namespace

void saveStockfish(const QString &folder)
{
    StockfishAlbum album(folder);
    FakeGitHub &github = album.github();
    album.save(QStringLiteral("question"));
    album.versions()->setChecksDaily(false);
    album.release(QStringLiteral("19"));
    album.save(QStringLiteral("current"));

    github.listAnswer = TestResponse{.hangs = true};
    album.check();
    album.save(QStringLiteral("checking"));
    album.versions()->cancel();
    github.listAnswer = TestResponse{.status = 403, .headers = {"X-RateLimit-Remaining: 0", "X-RateLimit-Reset: "
                                                                + QByteArray::number(QDateTime::currentSecsSinceEpoch() + 1500)}};
    album.check();
    album.waitFor(StockfishVersions::Failed);
    album.save(QStringLiteral("limit"));
    github.listAnswer.reset();
    github.site.stop();
    album.check();
    album.waitFor(StockfishVersions::Failed);
    album.save(QStringLiteral("offline"));
    github.site.start();

    album.release(QStringLiteral("20"));
    album.save(QStringLiteral("available"));
    album.save(QStringLiteral("hint-in-settings"), QStringLiteral("analysisSettings"));
    album.save(QStringLiteral("choices-in-appearance"), QStringLiteral("appearance"));
    album.check();
    album.waitFor(StockfishVersions::Idle);
    album.saveQuestion(QStringLiteral("confirmation"), QStringLiteral("Stockfish 20 laden …"));
    github.storageAnswer = [](const TestRequest &) { return TestResponse{.body = QByteArray(45'000'000, 'x'), .stalls = true}; };
    album.versions()->install();
    if (!AppWindow::waitUntil([&] { return album.versions()->progress() > 0.55; }))
        qFatal("The download does not proceed.");
    album.save(QStringLiteral("downloading"));
    album.versions()->cancel();
    album.save(QStringLiteral("continue"));
    github.storageAnswer = [](const TestRequest &) { return TestResponse{.body = QByteArray(kRealSize, 'x')}; };
    album.install(StockfishVersions::Verifying);
    // It only takes a moment, so the picture is taken before the thread can report its end.
    album.app().window()->grabWindow().save(folder + QStringLiteral("/stockfish-verifying.png"));
    album.waitFor(StockfishVersions::Failed);
    album.save(QStringLiteral("wrong-checksum"));
    github.storageAnswer = {};

    UpdateSettings full = github.settings();
    full.freeBytes = [](const QString &) { return 0; };
    album.versions()->setSource(full);
    album.install(StockfishVersions::Failed);
    album.save(QStringLiteral("no-space"));
    album.versions()->setSource(github.settings());

    album.release(QStringLiteral("20"), QStringLiteral("exits-at-start"), false);
    album.install(StockfishVersions::Failed);
    album.save(QStringLiteral("trial-failed"));
    album.release(QStringLiteral("20"), QStringLiteral("silent"), false);
    album.install(StockfishVersions::Testing);
    // The pictures take longer than the trial may.
    album.app().window()->grabWindow().save(folder + QStringLiteral("/stockfish-testing.png"));
    album.versions()->cancel();

    auto *analysis = album.app().singleton<GameAnalysis>("GameAnalysis");
    analysis->start();
    if (!AppWindow::waitUntil([&] { return analysis->state() == GameAnalysis::Finished; }))
        qFatal("The analysis does not end.");
    album.release(QStringLiteral("20"), {}, false);
    album.install(StockfishVersions::Installed);
    album.save(QStringLiteral("installed"));
    auto *settings = album.app().singleton<AnalysisSettings>("AnalysisSettings");
    settings->setEngine(QStringLiteral("bundled"));
    album.saveQuestion(QStringLiteral("removal"), QStringLiteral("Entfernen …"));

    addInstalledVersion(QStringLiteral("20"), "#!/does/not/exist\n");
    settings->setEngine(QStringLiteral("20"));
    analysis->start();
    if (!AppWindow::waitUntil([&] { return analysis->state() == GameAnalysis::Finished; }))
        qFatal("The analysis does not end.");
    album.save(QStringLiteral("fallback"), QStringLiteral("analysis"));
    qWarning().noquote() << album.app().errors().join(u'\n');
}
