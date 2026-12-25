// SPDX-License-Identifier: GPL-3.0-or-later
// Saves pictures of the user interface to the folder given as argument. Not a test: people look at them.
#include "album.h"
#include "analysis_screenshots.h"
#include "coach_screenshots.h"
#include "desktop_screenshots.h"
#include "fake_chesscom.h"
#include "friend/friend_screenshots.h"
#include "friend/presentation_screenshots.h"
#include "search_screenshots.h"
#include "stockfish_screenshots.h"

#include <QPainter>
#include <QPointingDevice>

namespace {

constexpr char kGame[] = R"([Event "Beispiel"]
[White "Anna Beispiel"]
[Black "Bernd Muster"]
[WhiteElo "1850"]
[BlackElo "1790"]
[Result "0-1"]

1. e4 {[%clk 0:09:58] Der beliebteste erste Zug.} e5 {[%clk 0:09:55]} 2. Nf3 {[%clk 0:09:50]} Nc6 {[%clk 0:09:41]}
(2... d6 3. d4 exd4 (3... Bg4? 4. dxe5 Bxf3 {gibt das Läuferpaar ab}) 4. Nxd4) 3. Bc4 {[%clk 0:09:40]} Nd4?
{[%clk 0:09:12] Ein Fehler, der auf eine Falle hofft.} 4. Nxe5?? {[%clk 0:09:01]} (4. Nxd4! exd4 5. O-O) Qg5
{[%clk 0:09:10]} 5. Nxf7 {[%clk 0:08:30]} Qxg2 {[%clk 0:09:02]} 6. Rf1 {[%clk 0:08:01]} Qxe4+ {[%clk 0:08:59]}
7. Be2 {[%clk 0:07:44]} Nf3# {[%clk 0:08:50]} 0-1)";

void highlights(Album &album, const QString &name)
{
    AppWindow &app = album.app();
    app.load(QStringLiteral("rnbqk2r/pppp1ppp/5n2/4p3/1b2P3/3P1N2/PPP2PPP/RNBQKB1R w KQkq - 1 4"));
    app.drag("b1", "c3");
    app.click("f6");
    BoardDrawing *drawing = app.session()->drawing();
    for (int color = 0; color < 4; ++color) {
        drawing->toggle(24 + color * 2, 24 + color * 2, color);
        drawing->toggle(25 + color * 2, 25 + color * 2, color);
        drawing->toggle(16 + color, 40 + color, color);
    }
    drawing->toggle(6, 21, 3);
    album.save(QStringLiteral("highlights-") + name, {700, 900});

    app.startOver();
    // Check next to a red mark, and a capture as the only move of the selected pawn
    app.load(QStringLiteral("rnbqkbnr/1pp2ppp/p2p4/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3"));
    app.drag("f1", "b5");
    app.click("a6");
    drawing->toggle(59, 59, 0);
    album.save(QStringLiteral("check-") + name, {700, 900});
    app.startOver();
}

// Every theme on its own, the choice, and all of them side by side: light above dark, four per row
void themes(Album &album)
{
    AppWindow &app = album.app();
    const QSize size(1360, 860);
    const QSize cell = size / 2;
    const QList<AppTheme> &themes = app.appearance()->themes();
    const int columns = 4;
    const int rows = static_cast<int>((themes.size() + columns - 1) / columns);
    QImage overview(cell.width() * columns, cell.height() * rows * 2, QImage::Format_RGB32);
    overview.fill(Qt::gray);
    QPainter painter(&overview);
    for (int i = 0; i < themes.size(); ++i) {
        for (const bool dark : {false, true}) {
            album.setLook(dark ? Appearance::Dark : Appearance::Light);
            app.appearance()->applyTheme(themes[i].id);
            const QString name = QStringLiteral("theme-%1-%2").arg(themes[i].id, dark ? "dark" : "light");
            const QImage picture = album.save(name, size);
            const QPoint corner(i % columns * cell.width(), (i / columns * 2 + dark) * cell.height());
            painter.drawImage(corner, picture.scaled(cell, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
            painter.setPen(dark ? Qt::white : Qt::black);
            painter.drawText(corner + QPoint(12, cell.height() - 16), themes[i].name);
        }
    }
    painter.end();
    overview.save(album.path(QStringLiteral("themes.png")));

    app.appearance()->applyTheme(QStringLiteral("ocean"));
    for (const bool dark : {false, true}) {
        album.setLook(dark ? Appearance::Dark : Appearance::Light);
        for (const QSize &window : {size, QSize(375, 812)}) {
            album.save(QStringLiteral("theme-choice-%1x%2-%3").arg(window.width()).arg(window.height()).arg(dark ? "dark" : "light"),
                       window, QStringLiteral("appearance"));
        }
    }
    app.appearance()->setPieceSet(QStringLiteral("angular"));
    album.save(QStringLiteral("theme-customized-375x812"), {375, 812}, QStringLiteral("appearance"));
    app.appearance()->reset();
    album.setLook(Appearance::Light);
}

} // namespace

int main(int argc, char **argv)
{
    const QTemporaryDir home;
    isolateFromDesktop(home);
    QGuiApplication application(argc, argv);
    setApplicationInfo();
    const QString folder = application.arguments().value(1, QStringLiteral("screenshots"));
    const QString part = application.arguments().value(2);
    if (part.isEmpty() || part == QStringLiteral("friend")) {
        saveFriend(folder);
        if (!part.isEmpty())
            return 0;
        QSettings().clear();
    }
    if (part.isEmpty() || part == QStringLiteral("presentation")) {
        savePresentation(folder);
        if (!part.isEmpty())
            return 0;
        QSettings().clear();
    }
    if (part.isEmpty() || part == QStringLiteral("stockfish")) {
        saveStockfish(folder);
        if (!part.isEmpty())
            return 0;
        QSettings().clear();
    }
    if (part.isEmpty() || part == QStringLiteral("desktop")) {
        {
            Album album(folder);
            saveDesktop(album);
            qWarning().noquote() << album.app().errors().join(u'\n');
        }
        if (!part.isEmpty())
            return 0;
        QSettings().clear();
    }
#ifdef STOCKFISH_PROGRAM
    if (part.isEmpty() || part == QStringLiteral("coach")) {
        Album album(folder, AppWindow::withoutInternet(), engineProgram(QStringLiteral(STOCKFISH_PROGRAM)));
        saveCoach(album);
        qWarning().noquote() << album.app().errors().join(u'\n');
        if (!part.isEmpty())
            return 0;
    }
    if (part.isEmpty() || part == QStringLiteral("analysis")) {
        {
            Album album(folder, AppWindow::withoutInternet(), engineProgram(QStringLiteral(STOCKFISH_PROGRAM)));
            saveAnalysis(album);
            qWarning().noquote() << album.app().errors().join(u'\n');
        }
        Album album(folder);
        saveAnalysisProblems(album);
        if (!part.isEmpty())
            return 0;
    }
#endif
    FakeChessCom site;
    Album album(folder, site.settings());
    AppWindow &app = album.app();

    const QList<QSize> sizes{{1360, 860}, {1024, 768}, {768, 1024}, {375, 812}, {360, 800}, {393, 852}, {412, 915},
                             {812, 375}, {800, 360}, {480, 640}, {360, 640}};
    saveSearch(album, site);
    // With "search" as second argument, only the pictures of the search
    if (part == QStringLiteral("search")) {
        if (!app.errors().isEmpty())
            qWarning().noquote() << app.errors().join(u'\n');
        return app.errors().isEmpty() ? 0 : 1;
    }
    for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
        album.setLook(mode);
        app.load(QString::fromUtf8(kGame));
        app.session()->goToEnd();
        app.session()->goBack();
        for (const QSize &size : sizes)
            album.save(QStringLiteral("analysis-%1x%2-%3").arg(size.width()).arg(size.height()).arg(look), size);
        for (const QString view : {"load", "appearance"}) {
            for (const QSize &size : {sizes[0], sizes[3], sizes[7]})
                album.save(QStringLiteral("%1-%2x%3-%4").arg(view).arg(size.width()).arg(size.height()).arg(look), size, view);
        }
        album.setLook(mode, 200);
        for (const QSize &size : {sizes[0], sizes[3], sizes[4], sizes[7], sizes[9], sizes[10]}) {
            for (const QString view : {"analysis", "load", "appearance"})
                album.save(QStringLiteral("text200-%1-%2x%3-%4").arg(view).arg(size.width()).arg(size.height()).arg(look), size, view);
        }
        album.setLook(mode);
    }

    app.load(QString::fromUtf8(kGame));
    app.session()->goToEnd();
    themes(album);
    app.session()->goToStart();
    app.drag("a2", "a3");
    app.session()->newGame();
    for (const QSize &size : {sizes[0], sizes[3]})
        album.save(QStringLiteral("unsaved-%1x%2").arg(size.width()).arg(size.height()), size);
    app.session()->confirmReplacement();
    QTest::qWait(300);

    album.setLook(Appearance::Dark);
    for (const auto &[name, light, dark] : {std::tuple("green", 0xebecd3, 0x769455), std::tuple("lightest", 0xf6e2d8, 0xc9705c),
                                            std::tuple("darkest", 0xc9ccd0, 0x7b828c)}) {
        app.appearance()->setLightSquares(QColor::fromRgb(light));
        app.appearance()->setDarkSquares(QColor::fromRgb(dark));
        highlights(album, QLatin1String(name));
    }
    app.appearance()->reset();
    album.setLook(Appearance::Light);

    app.load(QStringLiteral("4k3/P7/8/8/8/8/8/4K3 w - - 0 1"));
    app.click("a7");
    app.click("a8");
    album.save(QStringLiteral("promotion-375x812"), {375, 812});
    app.startOver();

    app.load(QStringLiteral("e4 e5 Ke3"));
    album.save(QStringLiteral("error-375x812"), {375, 812}, QStringLiteral("load"));
    app.load(QString::fromUtf8(kGame) + QStringLiteral("\n\n") + QString::fromUtf8(kGame));
    album.save(QStringLiteral("choice-375x812"), {375, 812}, QStringLiteral("load"));
    app.startOver();
    album.save(QStringLiteral("empty-1360x860"), {1360, 860});
    QTest::keyClick(app.window(), Qt::Key_Z);
    app.session()->drawing()->toggle(12, 28, 1);
    album.save(QStringLiteral("drawing-375x812"), {375, 812});
    QTest::keyClick(app.window(), Qt::Key_Z);

    QPointingDevice *finger = QTest::createTouchDevice();
    QTest::touchEvent(app.window(), finger).press(0, app.square("g1"));
    QTest::touchEvent(app.window(), finger).move(0, app.square("f2"));
    QTest::touchEvent(app.window(), finger).move(0, app.square("f3"));
    album.save(QStringLiteral("touch-drag-375x812"), {375, 812});
    QTest::touchEvent(app.window(), finger).release(0, app.square("f3"));

    app.resize({1360, 860});
    app.item(QStringLiteral("Board"))->forceActiveFocus(Qt::TabFocusReason);
    album.save(QStringLiteral("keyboard-1360x860"), {1360, 860});
    QTest::mouseClick(app.window(), Qt::LeftButton, {}, {50, 16});
    QTest::mouseMove(app.window(), {100, 60});
    album.save(QStringLiteral("menu-1360x860"), {1360, 860});
    if (!app.errors().isEmpty())
        qWarning().noquote() << app.errors().join(u'\n');
    return app.errors().isEmpty() ? 0 : 1;
}
