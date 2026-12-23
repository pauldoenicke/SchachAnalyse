// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis_screenshots.h"

#include "album.h"
#include "analysis/analysis_settings.h"
#include "analysis/game_analysis.h"
#include "engine_program.h"

namespace {

const QList<QSize> kSizes{{1360, 860}, {1024, 768}, {768, 1024}, {375, 812}, {360, 800}, {812, 375}, {360, 640}, {480, 640}};

QString sized(const QString &name, const QSize &size)
{
    return QStringLiteral("%1-%2x%3").arg(name).arg(size.width()).arg(size.height());
}

GameAnalysis *analysisOf(AppWindow &app)
{
    return app.singleton<GameAnalysis>("GameAnalysis");
}

void waitFor(AppWindow &app, GameAnalysis::State state)
{
    if (!QTest::qWaitFor([&] { return analysisOf(app)->state() == state; }, 120'000))
        qFatal("The analysis does not reach state %d", state);
}

void setTab(AppWindow &app, const char *tab)
{
    app.item(QStringLiteral("AnalysisPage"))->setProperty("chosenTab", tab);
}

// The finished analysis of the example in every size
void finished(Album &album, const QString &suffix)
{
    AppWindow &app = album.app();
    app.session()->goTo(12);
    for (const QSize &size : kSizes) {
        setTab(app, "moves");
        album.save(sized(QStringLiteral("moves-") + suffix, size), size);
        setTab(app, "overview");
        // On small windows the overview replaces the board.
        app.window()->setProperty("wantsOverview", true);
        album.save(sized(QStringLiteral("overview-") + suffix, size), size);
        app.window()->setProperty("wantsOverview", false);
        setTab(app, "moves");
    }
}

} // namespace

void saveAnalysis(Album &album)
{
    AppWindow &app = album.app();
    GameAnalysis *analysis = analysisOf(app);
    album.setLook(Appearance::Light);

    app.loadExample();
    for (const QSize &size : {kSizes[0], kSizes[3], kSizes[5]}) {
        album.save(sized(QStringLiteral("idle"), size), size);
        setTab(app, "overview");
        album.save(sized(QStringLiteral("idle-overview"), size), size);
        setTab(app, "moves");
    }

    analysis->setLevel(GameAnalysis::Thorough);
    analysis->start();
    if (!QTest::qWaitFor([&] { return analysis->evaluatedCount() == 6; }, 60'000))
        qFatal("The analysis does not proceed.");
    app.session()->goTo(30);
    for (const QSize &size : {kSizes[0], kSizes[3]})
        album.save(sized(QStringLiteral("running"), size), size);
    analysis->pause();
    for (const QSize &size : {kSizes[0], kSizes[3]})
        album.save(sized(QStringLiteral("paused"), size), size);
    analysis->setLevel(GameAnalysis::Normal);
    analysis->start();
    waitFor(app, GameAnalysis::Finished);

    for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
        album.setLook(mode);
        finished(album, QLatin1String(look));
        album.setLook(mode, 200);
        finished(album, QStringLiteral("text200-") + QLatin1String(look));
        album.setLook(mode);
    }

    album.setLook(Appearance::Dark);
    analysis->setFollowsBoard(true);
    app.session()->goTo(17);
    QTest::keyClick(app.window(), Qt::Key_B);
    for (const QSize &size : kSizes) {
        setTab(app, "lines");
        app.window()->setProperty("wantsOverview", true);
        album.save(sized(QStringLiteral("lines"), size), size);
        app.window()->setProperty("wantsOverview", false);
    }
    QTest::keyClick(app.window(), Qt::Key_B);
    setTab(app, "moves");
    QTest::keyClick(app.window(), Qt::Key_F);
    app.session()->goTo(31);
    album.save(QStringLiteral("mate-flipped-1360x860"), kSizes[0]);
    album.save(QStringLiteral("mate-flipped-375x812"), kSizes[3]);
    QTest::keyClick(app.window(), Qt::Key_F);
    app.session()->goToEnd();
    album.save(QStringLiteral("checkmate-1360x860"), kSizes[0]);

    // A variation that was tried out
    app.session()->goTo(12);
    QTest::qWait(300);
    app.session()->exploreLine(analysis->position().lines.constFirst().moves);
    QTest::qWait(1500);
    album.save(QStringLiteral("explored-1360x860"), kSizes[0]);
    analysis->setFollowsBoard(false);

    app.session()->goTo(12);
    for (const AppTheme &theme : app.appearance()->themes()) {
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            album.setLook(mode);
            app.appearance()->applyTheme(theme.id);
            album.save(QStringLiteral("theme-%1-%2").arg(theme.id, QLatin1String(look)), kSizes[0]);
        }
    }
    app.appearance()->reset();
    album.setLook(Appearance::Light);
    for (const QSize &size : {kSizes[0], kSizes[3], kSizes[5]})
        album.save(sized(QStringLiteral("settings"), size), size, QStringLiteral("analysisSettings"));

    analysis->setLocked(true);
    for (const QSize &size : {kSizes[0], kSizes[3]})
        album.save(sized(QStringLiteral("locked"), size), size);
    analysis->setLocked(false);

    app.session()->markSaved();
    app.load(QStringLiteral("1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 *"));
    QTest::keyClick(app.window(), Qt::Key_A);
    waitFor(app, GameAnalysis::Finished);
    app.session()->goToEnd();
    setTab(app, "overview");
    for (const QSize &size : {kSizes[0], kSizes[3]})
        album.save(sized(QStringLiteral("open"), size), size);
    app.load(QStringLiteral("r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5Q2/PPPP1PPP/RNB1K1NR w KQkq - 0 1"));
    setTab(app, "moves");
    QTest::qWait(1500);
    for (const QSize &size : {kSizes[0], kSizes[3]})
        album.save(sized(QStringLiteral("position"), size), size);
    analysis->setFollowsBoard(false);
}

void saveAnalysisProblems(Album &album)
{
    AppWindow &app = album.app();
    GameAnalysis *analysis = analysisOf(app);
    album.setLook(Appearance::Light);
    app.loadExample();
    analysis->start();
    waitFor(app, GameAnalysis::Failed);
    for (const QSize &size : {kSizes[0], kSizes[3], kSizes[5]})
        album.save(sized(QStringLiteral("failed"), size), size);
    app.startOver();
    analysis->setFollowsBoard(true);
    if (!QTest::qWaitFor([&] { return !analysis->errorText().isEmpty(); }))
        qFatal("No error");
    album.save(QStringLiteral("failed-position-1360x860"), kSizes[0]);
    analysis->setFollowsBoard(false);
}
