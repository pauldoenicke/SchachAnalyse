// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include "pieces/piece_sets.h"
#include "settings/contrast.h"
#include "settings/theme_catalog.h"

#include <QFile>
#include <QSet>

#include <array>
#include <cmath>

namespace {

QColor over(const QColor &front, const QColor &back)
{
    return mixed(back, QColor(front.rgb()), front.alphaF());
}

// Difference as people see it (CIE 1976), about 2 is just noticeable
double difference(const QColor &a, const QColor &b)
{
    const auto lab = [](const QColor &color) {
        const auto linear = [](double value) {
            return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
        };
        const double r = linear(color.redF()), g = linear(color.greenF()), blue = linear(color.blueF());
        const auto f = [](double t) { return t > 0.008856 ? std::cbrt(t) : 7.787 * t + 16.0 / 116; };
        const double x = f((0.4124 * r + 0.3576 * g + 0.1805 * blue) / 0.9505);
        const double y = f(0.2126 * r + 0.7152 * g + 0.0722 * blue);
        const double z = f((0.0193 * r + 0.1192 * g + 0.9505 * blue) / 1.089);
        return std::array{116 * y - 16, 500 * (x - y), 200 * (y - z)};
    };
    const auto first = lab(a), second = lab(b);
    return std::hypot(first[0] - second[0], first[1] - second[1], first[2] - second[2]);
}

} // namespace

class TestThemes : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // Not the text size of an earlier test, where the settings are the same for all of them
        QSettings().remove("appearance");
        app_ = std::make_unique<AppWindow>();
        QVERIFY(app_->open());
    }
    void init() { app_->appearance()->reset(); }
    void cleanupTestCase() { app_.reset(); }

    void entriesAreComplete();
    void contrastOfTexts_data();
    void contrastOfTexts();
    void highlights_data();
    void highlights();
    void classesLookTheSameEverywhere();
    void oneTapChangesEverything();
    void changesAreShownAndCanBeUndone();
    void tilesWorkByKeyboard();
    void choiceSurvivesRestart();
    void settingsFromBeforeThemesStay();

private:
    QColor color(const char *name) { return app_->singleton<QObject>("Theme")->property(name).value<QColor>(); }

    std::unique_ptr<AppWindow> app_;
};

void TestThemes::entriesAreComplete()
{
    QCOMPARE(themeCatalog().constFirst().id, "classic");
    QSet<QString> ids, names, looks;
    for (const AppTheme &theme : themeCatalog()) {
        ids << theme.id;
        names << theme.name;
        looks << theme.darkSquares.name() + theme.dark.window.name();
        QVERIFY(theme.pieceSet == "soft" || theme.pieceSet == "angular");
        QVERIFY2(theme.motif.isEmpty() || QFile::exists(":/backdrops/" + theme.motif + ".svg"), qPrintable(theme.id));
        for (const ThemeSurfaces &surfaces : {theme.light, theme.dark}) {
            for (const QColor &area : {surfaces.window, surfaces.windowEnd, surfaces.side, surfaces.panel, surfaces.raised, surfaces.ink})
                QVERIFY2(area.isValid(), qPrintable(theme.id));
        }
    }
    // Phones draw black symbols of the status bar over it in the light mode, and white ones in the dark mode.
    for (const AppTheme &theme : themeCatalog()) {
        for (const auto area : {&ThemeSurfaces::window, &ThemeSurfaces::windowEnd, &ThemeSurfaces::side}) {
            QVERIFY2(contrast(Qt::black, theme.light.*area) >= 4.5, qPrintable(theme.id));
            QVERIFY2(contrast(Qt::white, theme.dark.*area) >= 4.5, qPrintable(theme.id));
        }
    }
    QCOMPARE(ids.size(), themeCatalog().size());
    QCOMPARE(names.size(), themeCatalog().size());
    QCOMPARE(looks.size(), themeCatalog().size());
}

void TestThemes::contrastOfTexts_data()
{
    QTest::addColumn<QString>("theme");
    QTest::addColumn<int>("mode");
    for (const AppTheme &theme : themeCatalog()) {
        QTest::addRow("%s light", qPrintable(theme.id)) << theme.id << int(Appearance::Light);
        QTest::addRow("%s dark", qPrintable(theme.id)) << theme.id << int(Appearance::Dark);
    }
}

void TestThemes::contrastOfTexts()
{
    QFETCH(QString, theme);
    QFETCH(int, mode);
    app_->appearance()->applyTheme(theme);
    app_->appearance()->setColorMode(static_cast<Appearance::ColorMode>(mode));
    const ThemeSurfaces &surfaces = app_->appearance()->surfaces();
    const QList<std::pair<const char *, QColor>> areas{
        {"window", surfaces.window}, {"windowEnd", surfaces.windowEnd}, {"motif", surfaces.motif()}, {"side", surfaces.side},
        {"panel", surfaces.panel}, {"raised", surfaces.raised}, {"hovered", surfaces.hovered()}};
    const auto check = [&](const char *front, const char *back, const QColor &area, double minimum) {
        const double measured = contrast(color(front), area);
        QVERIFY2(measured >= minimum, qPrintable(QStringLiteral("%1 on %2: %3").arg(front, back).arg(measured)));
    };
    for (const auto &[name, area] : areas) {
        check("ink", name, area, 4.5);
        check("dim", name, area, 4.5);
        check("warning", name, area, 4.5);
        check("focus", name, area, 3);
    }
    for (const char *outcome : {"win", "loss"}) {
        check(outcome, "panel", surfaces.panel, 3);
        check(outcome, "raised", surfaces.raised, 3);
    }
    check("accentInk", "accent", color("accent"), 4.5);
    check("accentLine", "panel", surfaces.panel, 3);
    check("accentLine", "raised", surfaces.raised, 3);
}

void TestThemes::highlights_data()
{
    QTest::addColumn<QColor>("square");
    for (const AppTheme &theme : themeCatalog()) {
        QTest::addRow("%s light squares", qPrintable(theme.id)) << theme.lightSquares;
        QTest::addRow("%s dark squares", qPrintable(theme.id)) << theme.darkSquares;
    }
    for (const QVariant &board : app_->singleton<QObject>("Theme")->property("boards").toList()) {
        for (const char *part : {"light", "dark"})
            QTest::addRow("%s %s", qPrintable(board.toMap()["text"].toString()), part) << QColor(board.toMap()[part].toString());
    }
}

void TestThemes::highlights()
{
    QFETCH(QColor, square);
    using Looks = QList<std::pair<QString, QColor>>;
    const Looks plain{{"plain", square}, {"last move", over(color("lastMove"), square)}, {"target", over(color("target"), square)}};
    Looks framed{{"check", over(color("check"), square)}};
    const auto drawing = app_->singleton<QObject>("Theme")->property("drawing").value<QList<QColor>>();
    QCOMPARE(drawing.size(), 4);
    const float opacity = app_->singleton<QObject>("Theme")->property("drawingOpacity").toFloat();
    for (int i = 0; i < drawing.size(); ++i) {
        QColor mark = drawing.at(i);
        mark.setAlphaF(opacity);
        framed.append({QStringLiteral("mark %1").arg(i), over(mark, square)});
        // Tells a mark apart from a square without a frame, even in a similar color.
        QVERIFY(difference(over(color("markLine"), framed.last().second), framed.last().second) >= 15);
    }
    for (const Looks &looks : {plain, framed}) {
        for (int i = 0; i < looks.size(); ++i) {
            for (int j = 0; j < i; ++j) {
                const double measured = difference(looks[i].second, looks[j].second);
                QVERIFY2(measured >= 15, qPrintable(QStringLiteral("%1 and %2: %3").arg(looks[i].first, looks[j].first).arg(measured)));
            }
        }
    }
    // Each class has its own color for the last move. A frame makes up for boards in a similar color.
    const auto classSquares = app_->singleton<QObject>("Theme")->property("moveClassSquares").value<QList<QColor>>();
    const auto classLines = app_->singleton<QObject>("Theme")->property("moveClassLines").value<QList<QColor>>();
    QCOMPARE(classSquares.size(), 10);
    for (int i = 0; i < classSquares.size(); ++i) {
        QVERIFY2(contrast(classLines.at(i), square) >= 2, qPrintable(QString::number(i)));
        QVERIFY(difference(over(classSquares.at(i), square), over(color("selection"), square)) >= 15);
        QVERIFY(difference(over(classSquares.at(i), square), over(color("check"), square)) >= 15);
    }
    QVERIFY(contrast(color("bestMoveLine"), color("bestMove")) >= 4.5);
    // The hints of the coach consist of a dark and a light line, so one of them stands out on every square.
    QVERIFY(contrast(color("coach"), over(color("coachLine"), square)) >= 4.5);
    QVERIFY(contrast(color("coach"), square) >= 3 || contrast(over(color("coachLine"), square), square) >= 3);
    // The arrow for a better move is white with a frame, the arrows of the user have the colors of their marks.
    for (const QColor &drawn : drawing) {
        for (const char *arrow : {"bestMove", "bestMoveLine", "coach"})
            QVERIFY2(difference(drawn, color(arrow)) >= 25, arrow);
    }
    // The selection has the color of the last move and a frame around it.
    QVERIFY(contrast(color("selectionLine"), over(color("selection"), square)) >= 2);
    // Body of the black and outline of the white pieces
    QVERIFY(contrast(color("blackPlayer"), square) >= 2.5);
    QVERIFY(contrast(QColor("#55514e"), square) >= 1.6);
}

// The files contain the colors themselves, the board uses those of the theme.
void TestThemes::classesLookTheSameEverywhere()
{
    const auto colors = app_->singleton<QObject>("Theme")->property("moveClasses").value<QList<QColor>>();
    const QStringList files = app_->singleton<QObject>("MoveClasses")->property("files").toStringList();
    QCOMPARE(colors.size(), 10);
    QCOMPARE(files.size(), 10);
    QCOMPARE(app_->singleton<QObject>("MoveClasses")->property("names").toStringList(),
             QStringList({"Theorie", "Brillant", "Großartig", "Bester Zug", "Exzellent", "Gut", "Ungenauigkeit", "Fehler", "Verpasst", "Patzer"}));
    for (int i = 0; i < files.size(); ++i) {
        QFile file(":/icons/classification/" + files[i] + ".svg");
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY2(file.readAll().contains("r=\"12\" fill=\"" + colors[i].name().toUtf8() + '"'), qPrintable(files[i]));
        // The symbol is white and carries the meaning, no matter what is behind the circle.
        QVERIFY2(contrast(Qt::white, colors[i]) >= 3, qPrintable(files[i]));
    }
    for (const char *ink : {"barBlack", "barBlackInk"})
        QVERIFY(contrast(color(ink), color("barWhite")) >= 4.5);
}

void TestThemes::oneTapChangesEverything()
{
    app_->window()->setProperty("view", "appearance");
    app_->window()->grabWindow();
    app_->click(app_->itemWithText("Ozean"));
    const Appearance *look = app_->appearance();
    QCOMPARE(look->theme().id, "ocean");
    QCOMPARE(look->darkSquares(), look->theme().darkSquares);
    QCOMPARE(look->accent(), look->theme().accent);
    QCOMPARE(color("window"), look->surfaces().window);
    QVERIFY(!look->isCustomized());
    QVERIFY(app_->itemWithText("Ozean")->property("chosen").toBool());
    QVERIFY(!app_->itemWithText("Klassisch")->property("chosen").toBool());
    QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
}

void TestThemes::changesAreShownAndCanBeUndone()
{
    Appearance *look = app_->appearance();
    app_->window()->setProperty("view", "appearance");
    look->applyTheme("wood");
    look->setColorMode(Appearance::Dark);
    look->setTextSize(125);
    QVERIFY(!look->isCustomized()); // Mode and text size are independent of the theme.
    look->setPieceSet("angular");
    look->setAccent("#ff0000");
    QVERIFY(look->isCustomized());
    app_->window()->grabWindow();
    QVERIFY(app_->itemWithText("Angepasst. Wähle „Holz“ noch einmal, um das Theme wiederherzustellen."));
    app_->click(app_->itemWithText("Holz"));
    QVERIFY(!look->isCustomized());
    QCOMPARE(look->pieceSet(), "soft");
    QCOMPARE(look->colorMode(), Appearance::Dark);
    QCOMPARE(look->textSize(), 125);
}

void TestThemes::tilesWorkByKeyboard()
{
    app_->window()->setProperty("view", "appearance");
    app_->window()->grabWindow();
    app_->itemWithText("Klassisch")->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(app_->window(), Qt::Key_Tab);
    QTest::keyClick(app_->window(), Qt::Key_Space);
    QCOMPARE(app_->appearance()->theme().id, themeCatalog().at(1).id);
}

void TestThemes::choiceSurvivesRestart()
{
    app_->appearance()->applyTheme("night");
    app_->appearance()->setAccent("#00ff00");
    {
        AppWindow restarted;
        QCOMPARE(restarted.appearance()->theme().id, "night");
        QCOMPARE(restarted.appearance()->accent(), QColor("#00ff00"));
        QVERIFY(restarted.appearance()->isCustomized());
    }
    app_->appearance()->reset();
    QCOMPARE(app_->appearance()->theme().id, "classic");
    QVERIFY(!app_->appearance()->isCustomized());
}

void TestThemes::settingsFromBeforeThemesStay()
{
    QSettings settings;
    settings.clear();
    settings.setValue("appearance/colorMode", int(Appearance::Dark));
    settings.setValue("appearance/lightSquares", "#e6ebef");
    settings.setValue("appearance/darkSquares", "#5b84a8");
    settings.setValue("appearance/pieceSet", "angular");
    settings.sync();
    AppWindow updated;
    QCOMPARE(updated.appearance()->theme().id, "classic");
    QCOMPARE(updated.appearance()->darkSquares(), QColor("#5b84a8"));
    QCOMPARE(updated.appearance()->pieceSet(), "angular");
    QCOMPARE(updated.appearance()->colorMode(), Appearance::Dark);
    QVERIFY(updated.appearance()->isCustomized());
}

int main(int argc, char **argv)
{
    return runAppTest<TestThemes>(argc, argv);
}
#include "tst_themes.moc"
