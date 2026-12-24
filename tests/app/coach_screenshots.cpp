// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach_screenshots.h"

#include "album.h"
#include "analysis/game_analysis.h"
#include "analysis/move_preview.h"

namespace {

const QList<QSize> kSizes{{1360, 860}, {1024, 768}, {768, 1024}, {375, 812}, {360, 640}, {812, 375}};
constexpr int kWeakMove = 18; // 9... b5
constexpr int kGoodMove = 19; // 10. Nxb5

QString sized(const QString &name, const QSize &size)
{
    return QStringLiteral("%1-%2x%3").arg(name).arg(size.width()).arg(size.height());
}

// Every visible item of this type whose text begins like this
QList<QQuickItem *> movesIn(QQuickItem *root, const QString &type, const QString &text = {})
{
    QList<QQuickItem *> found;
    if (!root || !root->isVisible())
        return found;
    const QString name = QString::fromLatin1(root->metaObject()->className());
    if (name.startsWith(type) && root->isEnabled() && root->property("text").toString().startsWith(text))
        found << root;
    for (QQuickItem *child : root->childItems())
        found += movesIn(child, type, text);
    return found;
}

void savePreview(Album &album, const QString &name, const QSize &size, QQuickItem *move)
{
    if (!move)
        qFatal("No move for %s", qPrintable(name));
    album.app().singleton<MovePreview>("MovePreview")->show(move);
    album.save(name, size);
    album.app().singleton<MovePreview>("MovePreview")->close();
}

} // namespace

void saveCoach(Album &album)
{
    AppWindow &app = album.app();
    auto *analysis = app.singleton<GameAnalysis>("GameAnalysis");
    QQuickItem *page = app.item(QStringLiteral("AnalysisPage"));
    const auto setTab = [&](const char *tab) { page->setProperty("chosenTab", tab); };
    const auto everySize = [&](const QString &name) {
        for (const QSize &size : kSizes)
            album.save(sized(name, size), size);
    };
    const auto settle = [&] {
        if (!QTest::qWaitFor([&] { return analysis->position().complete; }, 60'000))
            qFatal("The position is not evaluated.");
    };

    album.setLook(Appearance::Dark);
    app.loadExample();
    setTab("coach");
    everySize(QStringLiteral("coach-idle"));
    analysis->start();
    if (!QTest::qWaitFor([&] { return analysis->state() == GameAnalysis::Finished; }, 120'000))
        qFatal("The analysis does not finish.");

    for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
        album.setLook(mode);
        for (const auto &[ply, move] : {std::pair(kWeakMove, "weak"), std::pair(kGoodMove, "good")}) {
            app.session()->goTo(ply);
            everySize(QStringLiteral("coach-%1-%2").arg(move, look));
        }
        album.setLook(mode, 200);
        app.session()->goTo(kWeakMove);
        everySize(QStringLiteral("coach-text200-%1").arg(look));
        album.setLook(mode);
        setTab("overview");
        for (const QSize &size : {kSizes[0], kSizes[3]})
            album.save(sized(QStringLiteral("coach-summary-%1").arg(look), size), size);
        setTab("coach");
    }

    // Both buttons on a phone, below the text, and where the coach covers the board
    const auto scrollToButtons = [&](const QSize &size) {
        app.window()->setProperty("view", QStringLiteral("analysis"));
        app.window()->setProperty("wantsOverview", true);
        app.resize(size);
        QQuickItem *bubble = app.item(QStringLiteral("CoachBubble"));
        bubble->setProperty("contentY", qMax(0.0, bubble->property("contentHeight").toDouble() - bubble->height()));
    };
    for (const int textSize : {100, 200}) {
        album.setLook(Appearance::Light, textSize);
        for (const QSize &size : {kSizes[3], kSizes[4], kSizes[5]}) {
            scrollToButtons(size);
            album.save(sized(QStringLiteral("coach-buttons-text%1").arg(textSize), size), size);
        }
    }
    // No key move, and why
    album.setLook(Appearance::Dark);
    auto *settings = app.singleton<AnalysisSettings>("AnalysisSettings");
    settings->setOnlyOwnMistakes(true);
    for (const QSize &size : {kSizes[0], kSizes[3]}) {
        scrollToButtons(size);
        album.save(sized(QStringLiteral("coach-no-key-move"), size), size);
        album.save(sized(QStringLiteral("analysis-settings"), size), size, QStringLiteral("analysisSettings"));
    }
    settings->setOnlyOwnMistakes(false);
    app.window()->setProperty("wantsOverview", false);

    app.session()->goToStart();
    album.save(QStringLiteral("coach-start-1360x860"), kSizes[0]);
    app.session()->goTo(kWeakMove);
    app.resize(kSizes[0]);
    app.click(app.itemWithText(QStringLiteral("Besseren Zug zeigen")));
    settle();
    album.save(QStringLiteral("coach-tried-out-1360x860"), kSizes[0]);
    setTab("moves");
    savePreview(album, QStringLiteral("preview-variation-1360x860"), kSizes[0], movesIn(app.item(QStringLiteral("VariationRow")), QStringLiteral("MoveButton")).constLast());
    app.session()->returnToGame();
    setTab("coach");

    // The small board in all places, as well as at the edges of the window
    analysis->setFollowsBoard(true);
    settle();
    for (const QSize &size : kSizes) {
        app.window()->setProperty("wantsOverview", true); // where there is no space below the board
        setTab("coach");
        app.resize(size);
        savePreview(album, sized(QStringLiteral("preview-coach"), size), size, movesIn(app.item(QStringLiteral("CoachText")), QStringLiteral("MoveLink")).constLast());
        setTab("lines");
        app.resize(size);
        const QList<QQuickItem *> moves = movesIn(app.item(QStringLiteral("EngineLines")), QStringLiteral("PreviewButton"));
        savePreview(album, sized(QStringLiteral("preview-line-first"), size), size, moves.constFirst());
        savePreview(album, sized(QStringLiteral("preview-line-last"), size), size, moves.constLast());
    }
    app.window()->setProperty("wantsOverview", false);
    app.resize(kSizes[0]);
    movesIn(app.item(QStringLiteral("EngineLines")), QStringLiteral("EngineLine_")).constFirst()->setProperty("expanded", true);
    album.save(QStringLiteral("line-expanded-1360x860"), kSizes[0]);
    analysis->setFollowsBoard(false);

    // Both meanings of the arrow and the hints of the coach on the lightest and the darkest board
    setTab("coach");
    for (const auto &[name, light, dark] : {std::tuple("lightest", 0xf6e2d8, 0xc9705c), std::tuple("darkest", 0xc9ccd0, 0x7b828c)}) {
        app.appearance()->setLightSquares(QColor::fromRgb(light));
        app.appearance()->setDarkSquares(QColor::fromRgb(dark));
        for (const auto &[ply, move] : {std::pair(kWeakMove, "instead"), std::pair(6, "continuation")}) {
            app.session()->goTo(ply);
            app.session()->drawing()->toggle(8, 24, 0);
            app.session()->drawing()->toggle(10, 26, 3);
            album.save(QStringLiteral("arrow-%1-%2").arg(move, name), kSizes[0]);
        }
    }
    app.appearance()->reset();
    app.session()->markSaved();
    album.setLook(Appearance::Dark);
    app.load(QStringLiteral("1. e4 e5 2. Nf3 Nc6 *"));
    app.session()->goToEnd();
    for (const QSize &size : {kSizes[0], kSizes[3]})
        album.save(sized(QStringLiteral("coach-open"), size), size);
}
