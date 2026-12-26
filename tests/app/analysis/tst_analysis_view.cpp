// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/analysis_settings.h"
#include "analysis/game_analysis.h"
#include "app_window.h"
#include "tests/app/wide_font.h"

#include <QJSValue>
#include <QPointingDevice>
#include <QQmlContext>
#include <QQmlExpression>
#include <QScopeGuard>
#include <QSignalSpy>

#include <algorithm>

namespace {

const QString kFinished = QStringLiteral("1. e4 e5 2. a3 h5 3. a4 h4 1-0");
const QString kOpen = QStringLiteral("1. e4 e5 2. Nf3 Nc6 *");

} // namespace

// The analysis in the real window, with a small engine for tests.
class TestAnalysisView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n'))); }

    void barShowsTheBetterSide();
    void barTurnsWithTheBoard();
    void barStaysWhileTheEngineThinks();
    void barCanBeHidden();
    void classesAppearEverywhere();
    void overviewShowsAccuracy();
    void overviewJumpsToMoves();
    void graphJumpsByMouseTouchAndKeyboard();
    void graphLeadsBackFromVariations();
    void graphShowsWhoIsBetter();
    void graphLeavesGaps();
    void onlyTheVisibleGraphExists();
    void playsVariations();
    void showsTheBestMove();
    void pausesAndContinues();
    void explainsErrors();
    void explainsADeviceThatCannotRunTheEngine();
    void explainsErrorsOfTriedMoves();
    void newLevelKeepsResults();
    void explainsOpenGames();
    void evaluatesSinglePositions();
    void lockHidesEverything();
    void newGameDuringTheAnalysis();
    void settingsPage();
    void choiceOfTheEngine();
    void everythingFits_data();
    void everythingFits();
    void smallWindowsShowTheOverviewInsteadOfTheBoard();
    void smallWindowsShowTheBestMove();
    void draggingInTheGraphKeepsTheOverview();
    void staysUsable();

private:
    GameAnalysis *analysis() { return app_->singleton<GameAnalysis>("GameAnalysis"); }
    AnalysisSettings *settings() { return app_->singleton<AnalysisSettings>("AnalysisSettings"); }
    void press(Qt::Key key, Qt::KeyboardModifiers modifiers = {}) { QTest::keyClick(app_->window(), key, modifiers); }
    // Until the state is reached
    void waitFor(GameAnalysis::State state) { QVERIFY(AppWindow::waitUntil([&] { return analysis()->state() == state; })); }
    void analyze(const QString &pgn, const QString &mode = {})
    {
        mode_ = mode;
        app_->load(pgn);
        press(Qt::Key_A);
        waitFor(GameAnalysis::Finished);
    }
    // Nothing uses this level to the end, so nothing comes from the cache, and the search never ends.
    void analyzeForever(const QString &pgn)
    {
        mode_ = "ignores-time";
        analysis()->setLevel(GameAnalysis::Thorough);
        app_->load(pgn);
        app_->window()->grabWindow();
    }
    void showTab(const char *tab) { app_->item("AnalysisPage")->setProperty("chosenTab", tab); app_->window()->grabWindow(); }
    // Every visible item of this type
    QList<QQuickItem *> all(const QString &type)
    {
        QList<QQuickItem *> found;
        QList<QQuickItem *> open{app_->window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeFirst();
            if (!item->isVisible())
                continue;
            if (QString::fromLatin1(item->metaObject()->className()).startsWith(type + "_QML"))
                found << item;
            open += item->childItems();
        }
        return found;
    }
    QString menuTitles()
    {
        QObject *bar = app_->window()->property("menuBar").value<QObject *>();
        return QQmlExpression(qmlContext(bar), bar, "Array.from({length: count}, (_, i) => menuAt(i).title.replace('&', '')).join(' ')").evaluate().toString();
    }

    QString mode_;
    std::unique_ptr<QPointingDevice> finger_{QTest::createTouchDevice()};
    std::unique_ptr<AppWindow> app_;
};

void TestAnalysisView::initTestCase()
{
    app_ = std::make_unique<AppWindow>(AppWindow::withoutInternet(), engineProgram(TEST_ENGINE, [this] { return QStringList(mode_); }));
    QVERIFY(app_->open());
}

void TestAnalysisView::init()
{
    mode_.clear();
    analysis()->setLocked(true); // ends the engine, the next one starts with the new mode
    analysis()->setLocked(false);
    analysis()->setFollowsBoard(false);
    analysis()->setLevel(GameAnalysis::Normal);
    settings()->reset();
    app_->startOver();
    if (app_->item("Board")->property("flipped").toBool())
        press(Qt::Key_F);
    app_->window()->setProperty("view", "analysis");
    QVERIFY(app_->open()); // Another window may have had the focus.
    showTab("moves");
}

void TestAnalysisView::barShowsTheBetterSide()
{
    QQuickItem *bar = app_->item("EvaluationBar");
    QVERIFY(bar);
    QVERIFY(!bar->property("known").toBool());
    analyze(kFinished, "mates");
    const QQuickItem *label = bar->childItems().constLast();
    const auto number = [&] { return label->property("text").toString(); };
    // White is to move and wins.
    QTRY_COMPARE(bar->property("white").toDouble(), 1.0);
    QCOMPARE(number(), "M3");
    QVERIFY(label->y() > bar->height() / 2);
    press(Qt::Key_Right);
    QTRY_COMPARE(bar->property("white").toDouble(), 0.0);
    QCOMPARE(number(), "M3");
    QVERIFY(label->y() < bar->height() / 2);

    // A mate on the board
    app_->load("1. f3 e5 2. g4 Qh4# 0-1");
    press(Qt::Key_A);
    press(Qt::Key_End);
    QTRY_COMPARE(number(), "0-1");

    app_->load("7k/8/8/8/8/8/8/K5Q1 w - - 0 1");
    analysis()->setLocked(true);
    analysis()->setLocked(false);
    mode_.clear();
    press(Qt::Key_A);
    QTRY_COMPARE(number(), "0,3");
    QTRY_VERIFY(bar->property("white").toDouble() > 0.5 && bar->property("white").toDouble() < 0.6);
}

void TestAnalysisView::barTurnsWithTheBoard()
{
    analyze(kFinished);
    QQuickItem *bar = app_->item("EvaluationBar");
    QQuickItem *fill = bar->childItems().constFirst();
    QCOMPARE(qRound(fill->y() + fill->height()), qRound(bar->height() - 1));
    press(Qt::Key_F);
    QCOMPARE(fill->y(), 1.0);
    // Above the board on a phone
    app_->resize({375, 812});
    QVERIFY(bar->property("horizontal").toBool());
    QCOMPARE(qRound(fill->x() + fill->width()), qRound(bar->width() - 1));
    press(Qt::Key_F);
    QCOMPARE(fill->x(), 1.0);
    QVERIFY(AppWindow::area(bar).bottom() <= AppWindow::area(app_->item("Board")).top());
}

void TestAnalysisView::barStaysWhileTheEngineThinks()
{
    analyze(kFinished);
    QQuickItem *bar = app_->item("EvaluationBar");
    QVERIFY(bar->property("known").toBool());
    QSignalSpy changes(bar, SIGNAL(knownChanged()));
    app_->session()->exploreLine({"h2h3"});
    QVERIFY(AppWindow::waitUntil([&] { return !analysis()->position().valid; }));
    QVERIFY(AppWindow::waitUntil([&] { return analysis()->position().valid; }));
    QCOMPARE(changes.size(), 0);
}

void TestAnalysisView::barCanBeHidden()
{
    const double before = app_->item("Board")->width();
    press(Qt::Key_W);
    QVERIFY(!app_->item("EvaluationBar"));
    app_->window()->grabWindow();
    QVERIFY(app_->item("Board")->width() >= before);
    press(Qt::Key_W);
    QVERIFY(app_->item("EvaluationBar"));
}

void TestAnalysisView::classesAppearEverywhere()
{
    analyze(kFinished, "mates");
    const MoveEvaluation miss = analysis()->moves()->at(3);
    QCOMPARE(miss.moveClass, MoveEvaluation::Miss);
    app_->session()->goTo(miss.node);
    app_->window()->grabWindow();
    const auto icons = [&](const QString &place) {
        int count = 0;
        QQuickItem *root = app_->item(place);
        for (const QQuickItem *icon : all("ClassIcon")) {
            if (root->isAncestorOf(icon) && icon->property("source").toString() == "qrc:/icons/classification/miss.svg")
                ++count;
        }
        return count;
    };
    QCOMPARE(icons("Board"), 1);
    QCOMPARE(icons("MoveVerdict"), 1);
    QCOMPARE(icons("MoveList"), 5);
    QCOMPARE(icons("EvaluationGraph"), 5);
    QVERIFY(app_->itemWithText("2. a3 – Verpasst"));
    showTab("overview");
    QCOMPARE(icons("GameOverview"), 1);

    // The squares have the color of the class, too.
    const auto colors = app_->singleton<QObject>("Theme")->property("moveClassSquares").value<QList<QColor>>();
    int colored = 0;
    for (QQuickItem *square : all("BoardSquare"))
        colored += square->childItems().constFirst()->property("color").value<QColor>() == colors.at(MoveEvaluation::Miss);
    QCOMPARE(colored, 2);

    // On the corner of the target square, also on a turned board
    for (int turn = 0; turn < 2; ++turn) {
        QQuickItem *board = app_->item("Board");
        QQuickItem *badge = nullptr;
        for (QQuickItem *icon : all("ClassIcon")) {
            if (board->isAncestorOf(icon))
                badge = icon;
        }
        const double size = board->property("squareSize").toDouble();
        const QPointF corner = app_->square("a3") + QPointF(size, -size) / 2;
        QVERIFY(QLineF(AppWindow::area(badge).center(), corner).length() < size * 0.25);
        press(Qt::Key_F);
        app_->window()->grabWindow();
    }
}

void TestAnalysisView::overviewShowsAccuracy()
{
    analyze("1. f3 e5 2. g4 Qh4# 0-1");
    showTab("overview");
    QVERIFY(analysis()->blackAccuracy() - analysis()->whiteAccuracy() > 1);
    QList<QQuickItem *> boxes;
    for (QQuickItem *item : app_->item("GameOverview")->findChildren<QQuickItem *>()) {
        if (item->property("shown").isValid() && item->property("ink").isValid())
            boxes << item;
    }
    QCOMPARE(boxes.size(), 2);
    std::ranges::sort(boxes, {}, [](QQuickItem *box) { return AppWindow::area(box).left(); });
    const auto shown = [](double accuracy) { return QLocale(QLocale::German).toString(accuracy, 'f', 1); };
    QCOMPARE(boxes[0]->property("shown").toString(), shown(analysis()->whiteAccuracy()));
    QCOMPARE(boxes[1]->property("shown").toString(), shown(analysis()->blackAccuracy()));
    QCOMPARE(boxes[0]->property("color").value<QColor>(), QColor(Qt::white));
}

void TestAnalysisView::overviewJumpsToMoves()
{
    analyze(kFinished, "mates");
    showTab("overview");
    QQuickItem *row = nullptr;
    for (QQuickItem *candidate : all("ClassRow")) {
        if (candidate->property("moveClass").toInt() == MoveEvaluation::Miss)
            row = candidate;
    }
    QVERIFY(row);
    // Name, White, symbol, Black
    const QList<QQuickItem *> cells = row->childItems();
    QCOMPARE(cells.at(1)->property("text").toString(), "2");
    QCOMPARE(cells.at(3)->property("text").toString(), "3");
    const auto node = [&](int ply) { return analysis()->moves()->at(ply).node; };
    cells.at(1)->forceActiveFocus(Qt::TabFocusReason); // scrolls there
    app_->click(cells.at(1));
    QCOMPARE(app_->session()->currentNode(), node(3));
    app_->click(cells.at(1));
    QCOMPARE(app_->session()->currentNode(), node(5));
    app_->click(cells.at(1));
    QCOMPARE(app_->session()->currentNode(), node(3));
    app_->click(cells.at(0));
    QCOMPARE(app_->session()->currentNode(), node(4));

    QTest::touchEvent(app_->window(), finger_.get()).press(0, AppWindow::center(cells.at(3)));
    QTest::touchEvent(app_->window(), finger_.get()).release(0, AppWindow::center(cells.at(3)));
    QCOMPARE(app_->session()->currentNode(), node(6));

    cells.at(1)->forceActiveFocus(Qt::TabFocusReason);
    press(Qt::Key_Space);
    QCOMPARE(app_->session()->currentNode(), node(3));
    press(Qt::Key_Tab);
    press(Qt::Key_Space);
    QCOMPARE(app_->session()->currentNode(), node(4));
}

void TestAnalysisView::graphJumpsByMouseTouchAndKeyboard()
{
    analyze(kFinished);
    app_->window()->grabWindow();
    QQuickItem *graph = app_->item("EvaluationGraph");
    QVERIFY(graph);
    const auto at = [&](double ply) { return graph->mapToScene({graph->width() * ply / 6, graph->height() / 2}).toPoint(); };
    const auto shown = [&] { return analysis()->moves()->rowOf(app_->session()->currentNode()); };

    QTest::mouseClick(app_->window(), Qt::LeftButton, {}, at(4));
    QCOMPARE(shown(), 4);
    QTest::mousePress(app_->window(), Qt::LeftButton, {}, at(4));
    QTest::mouseMove(app_->window(), at(3));
    QTest::mouseMove(app_->window(), at(2));
    QCOMPARE(shown(), 2);
    QTest::mouseMove(app_->window(), at(1));
    QTest::mouseRelease(app_->window(), Qt::LeftButton, {}, at(1));
    QCOMPARE(shown(), 1);

    QTest::touchEvent(app_->window(), finger_.get()).press(0, at(5));
    QTest::touchEvent(app_->window(), finger_.get()).release(0, at(5));
    QCOMPARE(shown(), 5);

    // Follows the board, and the arrow keys work while it has the focus.
    press(Qt::Key_Home);
    QCOMPARE(graph->property("value").toInt(), 0);
    graph->forceActiveFocus(Qt::TabFocusReason);
    press(Qt::Key_Right);
    press(Qt::Key_Right);
    QCOMPARE(shown(), 2);
    press(Qt::Key_Left);
    QCOMPARE(shown(), 1);
    QCOMPARE(graph->property("value").toInt(), 1);
}

void TestAnalysisView::graphLeadsBackFromVariations()
{
    analyze(kFinished);
    const int node = analysis()->moves()->at(3).node;
    app_->session()->goTo(node);
    app_->session()->exploreLine({"g8f6"});
    QVERIFY(app_->session()->currentNode() != node);
    app_->window()->grabWindow();
    app_->click(app_->item("EvaluationGraph")); // the middle, where the variation begins
    QCOMPARE(app_->session()->currentNode(), node);
}

void TestAnalysisView::graphShowsWhoIsBetter()
{
    analyze(kFinished, "mates");
    app_->window()->grabWindow();
    QQuickItem *graph = app_->item("EvaluationGraph");
    // White wins at the start, Black after the first move. The first point is a corner.
    const auto y = [&](const char *areas, int point) {
        return graph->property(areas).value<QJSValue>().toVariant().toList().constFirst().toList().at(point).toPointF().y();
    };
    QCOMPARE(y("whiteAreas", 0), graph->height());
    QCOMPARE(y("blackAreas", 0), 0.0);
    for (const char *areas : {"whiteAreas", "blackAreas"}) {
        QCOMPARE(y(areas, 1), 0.0);
        QCOMPARE(y(areas, 2), graph->height());
    }
}

void TestAnalysisView::onlyTheVisibleGraphExists()
{
    analyze(kFinished);
    const auto graphs = [&] {
        app_->window()->grabWindow();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        int count = 0;
        for (const QQuickItem *item : app_->window()->findChildren<QQuickItem *>())
            count += QString::fromLatin1(item->metaObject()->className()).startsWith("EvaluationGraph_QML");
        return count;
    };
    QCOMPARE(graphs(), 1);
    app_->resize({375, 812});
    QCOMPARE(graphs(), 0);
    showTab("overview");
    QCOMPARE(graphs(), 1);
}

void TestAnalysisView::graphLeavesGaps()
{
    settings()->setThreads(1); // Several engines would not keep the order.
    app_->load(kFinished);
    // The shown position goes first, then the game from its end.
    const auto stop = connect(analysis()->moves(), &QAbstractItemModel::dataChanged, analysis(), [this] {
        if (analysis()->evaluatedCount() == 3)
            analysis()->pause();
    });
    press(Qt::Key_A);
    waitFor(GameAnalysis::Paused);
    disconnect(stop);
    app_->window()->grabWindow();
    QQuickItem *graph = app_->item("EvaluationGraph");
    for (const char *areas : {"whiteAreas", "blackAreas"}) {
        const QVariantList runs = graph->property(areas).value<QJSValue>().toVariant().toList();
        QCOMPARE(runs.size(), 1);
        // Two positions between two corners
        const QVariantList run = runs.constFirst().toList();
        QCOMPARE(run.size(), 4);
        QCOMPARE(run.constFirst().toPointF().x(), graph->width() * 5 / 6);
        QCOMPARE(run.constLast().toPointF().x(), graph->width());
    }
}

void TestAnalysisView::playsVariations()
{
    analyze(kFinished);
    QVERIFY(!app_->itemWithText("1. d4 d5"));
    press(Qt::Key_V);
    app_->window()->grabWindow();
    QVERIFY(analysis()->followsBoard());
    QVERIFY(app_->itemWithText("1. e4 e5"));
    app_->click(app_->itemWithText("1. d4 d5"));
    QCOMPARE(app_->session()->lastMove(), "1. d4");
    QVERIFY(AppWindow::waitUntil([&] { return analysis()->position().valid; }));
    QCOMPARE(app_->item("Board")->property("moveClass").toInt(), -1);
    press(Qt::Key_Right);
    QCOMPARE(app_->session()->lastMove(), "1… d5");
    // The played moves stay as they were.
    QCOMPARE(analysis()->positionCount(), 7);
    press(Qt::Key_V);
    app_->window()->grabWindow();
    QVERIFY(!analysis()->followsBoard());
    QVERIFY(!app_->itemWithText("1. d4 d5"));
}

void TestAnalysisView::showsTheBestMove()
{
    app_->load(kFinished);
    QCOMPARE(all("BoardArrow").size(), 0);
    analyze(kFinished);
    app_->window()->grabWindow();
    const auto arrows = [this] {
        QList<QQuickItem *> found = all("BoardArrow");
        // The other ones explain the arrow in the panel.
        found.removeIf([this](QQuickItem *arrow) { return !app_->item("Board")->isAncestorOf(arrow); });
        return found;
    };
    QCOMPARE(arrows().size(), 1);
    // From e2 to e4, as in the first variation
    QCOMPARE(arrows().constFirst()->property("outline").value<QList<QPointF>>(),
             app_->session()->drawing()->shape(12, 28, 0).outline());
    press(Qt::Key_B);
    QCOMPARE(arrows().size(), 0);
    app_->click(app_->itemWithText("Besten Zug zeigen"));
    QCOMPARE(arrows().size(), 1);
    // Another game has none until it is evaluated.
    app_->load(kOpen);
    QCOMPARE(arrows().size(), 0);
}

void TestAnalysisView::pausesAndContinues()
{
    analyzeForever(kFinished);
    app_->click(app_->itemWithText("Partie analysieren"));
    QCOMPARE(analysis()->state(), GameAnalysis::Running);
    app_->window()->grabWindow();
    QVERIFY(app_->itemWithText("0 von 7 Stellungen"));
    app_->click(app_->itemWithText("Analyse anhalten"));
    QCOMPARE(analysis()->state(), GameAnalysis::Paused);
    QVERIFY(app_->itemWithText("Angehalten bei 0 von 7"));
    app_->click(app_->itemWithText("Analyse fortsetzen"));
    QCOMPARE(analysis()->state(), GameAnalysis::Running);
    press(Qt::Key_A);
    QCOMPARE(analysis()->state(), GameAnalysis::Paused);
}

void TestAnalysisView::explainsErrors()
{
    mode_ = "crashes";
    analysis()->setLevel(GameAnalysis::Fast); // not in the cache
    app_->load(kFinished);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    press(Qt::Key_A);
    waitFor(GameAnalysis::Failed);
    app_->window()->grabWindow();
    QVERIFY(app_->itemWithText(analysis()->errorText()));
    mode_.clear();
    app_->click(app_->itemWithText("Erneut versuchen"));
    waitFor(GameAnalysis::Finished);

    // Only for the position on the board
    analysis()->setLocked(true);
    analysis()->setLocked(false);
    app_->load("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    mode_ = "crashes";
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    press(Qt::Key_V);
    QVERIFY(AppWindow::waitUntil([&] { return !analysis()->errorText().isEmpty(); }));
    app_->window()->grabWindow();
    mode_.clear();
    app_->click(app_->itemWithText("Erneut versuchen"));
    QVERIFY(AppWindow::waitUntil([&] { return analysis()->position().complete; }));
}

// Android with memory pages of 16 KB refuses the official Stockfish.
void TestAnalysisView::explainsADeviceThatCannotRunTheEngine()
{
#ifndef Q_OS_LINUX
    QSKIP("Only programs for Linux and Android have this property.");
#endif
    int starts = 0;
    AppWindow app(AppWindow::withoutInternet(), engineProgram(QStringLiteral(TEST_ENGINE), [&starts] {
        ++starts;
        return QStringList{"exits-at-start"};
    }, 16384));
    QVERIFY(app.open({412, 915}));
    auto *analysis = app.singleton<GameAnalysis>("GameAnalysis");
    analysis->setLevel(GameAnalysis::Thorough); // not in the cache
    app.load(kFinished);
    const QString text = "Dieses Gerät kann das mitgelieferte Stockfish nicht ausführen, deshalb gibt es hier keine Bewertung. Alles andere funktioniert wie gewohnt.";
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    QTest::keyClick(app.window(), Qt::Key_A);
    QTRY_COMPARE(analysis->errorText(), text);
    // Neither a second try by the app nor one that is offered
    QCOMPARE(starts, 1);
    app.window()->grabWindow();
    QVERIFY(app.itemWithText(text));
    QVERIFY(!app.itemWithText("Erneut versuchen"));
    QTest::keyClick(app.window(), Qt::Key_A);
    analysis->retry();
    // The next game says so at once, and everything else works.
    app.load(kOpen);
    QCOMPARE(app.session()->game().mainLine().size(), 5);
    app.window()->grabWindow();
    QVERIFY(app.itemWithText(text));
    QVERIFY(!app.itemWithText("Stellung bewerten") && !app.itemWithText("Partie analysieren"));
    analysis->setFollowsBoard(true);
    app.session()->goToEnd();
    QTest::qWait(20);
    analysis->setFollowsBoard(false);
    QCOMPARE(starts, 1);
    analysis->setLevel(GameAnalysis::Fast);
    QVERIFY2(app.errors().isEmpty(), qPrintable(app.errors().join('\n')));
}

void TestAnalysisView::explainsErrorsOfTriedMoves()
{
    analyze(kFinished);
    analysis()->setLocked(true);
    analysis()->setLocked(false);
    // The game itself comes from the cache, so the engine only crashes at the first real search.
    analyze(kFinished, "crashes");
    QVERIFY(!analysis()->followsBoard());
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Analysis failed"));
    app_->session()->exploreLine({"g2g3"});
    QVERIFY(AppWindow::waitUntil([&] { return !analysis()->errorText().isEmpty(); }));
    for (const QSize size : {QSize(1360, 860), QSize(375, 812)}) {
        app_->resize(size);
        QVERIFY(app_->itemWithText(analysis()->errorText()));
        QVERIFY(app_->itemWithText("Erneut versuchen"));
    }
    mode_.clear();
    app_->click(app_->itemWithText("Erneut versuchen"));
    QVERIFY(AppWindow::waitUntil([&] { return analysis()->position().complete; }));
    app_->window()->grabWindow();
    QVERIFY(!app_->itemWithText("Erneut versuchen"));
}

void TestAnalysisView::newLevelKeepsResults()
{
    analyze(kFinished, "mates");
    QVERIFY(!app_->itemWithText("Neu analysieren"));
    app_->window()->setProperty("view", "analysisSettings");
    app_->window()->grabWindow();
    app_->click(app_->itemWithText(QStringLiteral("Schnell, etwa %1 s").arg(analysis()->expectedSeconds(GameAnalysis::Fast))));
    app_->window()->grabWindow();
    QCOMPARE(analysis()->evaluatedCount(), 7);
    QVERIFY(app_->itemWithText("Die bisherigen Ergebnisse bleiben, bis du die Partie neu analysierst."));
    QVERIFY(app_->itemWithText("Neu analysieren"));
    app_->window()->setProperty("view", "analysis");
    showTab("overview");
    QVERIFY(!all("ClassRow").isEmpty());
    app_->click(app_->itemWithText("Neu analysieren"));
    waitFor(GameAnalysis::Finished);
    app_->window()->grabWindow();
    QVERIFY(!app_->itemWithText("Neu analysieren"));
    QVERIFY(!analysis()->isOutdated());
}

void TestAnalysisView::explainsOpenGames()
{
    analyze(kOpen);
    // Evaluation and variations are there, classes are not.
    QVERIFY(analysis()->followsBoard());
    QCOMPARE(all("ClassIcon").size(), 0);
    showTab("overview");
    QVERIFY(app_->itemWithText("Genauigkeit, Zugklassen und Präsentieren gibt es nur für beendete Partien. Diese Partie ist noch offen."));
    QVERIFY(!app_->itemWithText("Genauigkeit"));
    QCOMPARE(all("ClassRow").size(), 0);
}

void TestAnalysisView::evaluatesSinglePositions()
{
    app_->load("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    app_->window()->grabWindow();
    app_->click(app_->itemWithText("Stellung bewerten"));
    QVERIFY(AppWindow::waitUntil([&] { return analysis()->position().complete; }));
    app_->window()->grabWindow();
    QVERIFY(app_->itemWithText("+0,3"));
    QVERIFY(!app_->itemWithText("Stellung bewerten"));
    QVERIFY(!app_->item("EvaluationGraph"));
    showTab("overview");
    QVERIFY(app_->itemWithText("Genauigkeit, Zugklassen und Präsentieren gibt es nur für beendete Partien. Das hier ist eine einzelne Stellung."));
}

void TestAnalysisView::lockHidesEverything()
{
    analyze(kFinished, "mates");
    press(Qt::Key_V);
    showTab("overview");
    QCOMPARE(menuTitles(), "Datei Partie Analyse Ansicht");
    app_->window()->setProperty("view", "analysisSettings");

    analysis()->setLocked(true);
    QCOMPARE(app_->window()->property("view").toString(), "analysis");
    QCOMPARE(menuTitles(), "Datei Partie Ansicht");
    const auto nothingIsShown = [&] {
        for (const char *type : {"EvaluationBar", "EvaluationGraph", "MoveVerdict", "AnalysisStatus", "EngineLines", "GameOverview",
                                 "PanelTabs", "ClassIcon", "BoardArrow", "AnalysisSettingsPage", "LevelChoice"}) {
            if (app_->item(type)) {
                qWarning("%s is visible", type);
                return false;
            }
        }
        return true;
    };
    const bool followed = analysis()->followsBoard();
    for (const QSize size : {QSize(1360, 860), QSize(1024, 768), QSize(375, 812), QSize(360, 640), QSize(812, 375)}) {
        app_->resize(size);
        QVERIFY(app_->item("MoveList"));
        QVERIFY(nothingIsShown());
        for (const Qt::Key key : {Qt::Key_A, Qt::Key_V, Qt::Key_B, Qt::Key_W})
            press(key);
        press(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
        app_->window()->setProperty("wantsOverview", true);
        press(Qt::Key_Right);
        QTest::qWait(20);
        QVERIFY(nothingIsShown());
        app_->window()->setProperty("wantsOverview", false);
        QCOMPARE(app_->window()->property("view").toString(), "analysis");
        QCOMPARE(analysis()->state(), GameAnalysis::Idle);
        QVERIFY(!analysis()->position().valid);
        QCOMPARE(analysis()->followsBoard(), followed);
        QVERIFY(settings()->showsBar());
    }

    analysis()->setLocked(false);
    QCOMPARE(menuTitles(), "Datei Partie Analyse Ansicht");
    QVERIFY(app_->item("EvaluationBar"));
}

void TestAnalysisView::newGameDuringTheAnalysis()
{
    analyzeForever(kFinished);
    press(Qt::Key_A);
    QVERIFY(AppWindow::waitUntil([&] { return analysis()->position().valid; }));
    app_->load("1. d4 d5 1/2-1/2");
    app_->window()->grabWindow();
    QCOMPARE(analysis()->state(), GameAnalysis::Idle);
    QVERIFY(app_->itemWithText("Partie analysieren"));
    QTest::qWait(30);
    QVERIFY(!app_->item("EvaluationBar")->property("known").toBool());
    QCOMPARE(all("ClassIcon").size(), 0);
}

void TestAnalysisView::settingsPage()
{
    press(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(app_->window()->property("view").toString(), "analysisSettings");
    app_->window()->grabWindow();
    // How much fits into the page depends on the font.
    const auto clickAfterScrolling = [&](QQuickItem *item) {
        item->forceActiveFocus(Qt::TabFocusReason);
        app_->window()->grabWindow();
        app_->click(item);
    };
    clickAfterScrolling(app_->itemWithText("64 MB"));
    QCOMPARE(settings()->memory(), 64);
    for (QQuickItem *button : all("ChoiceButton")) {
        if (button->property("text").toString() == "5")
            clickAfterScrolling(button);
    }
    QCOMPARE(settings()->lineCount(), 5);
    clickAfterScrolling(app_->itemWithText("Bewertungsbalken"));
    QVERIFY(!settings()->showsBar());
    clickAfterScrolling(app_->itemWithText(QStringLiteral("Schnell, etwa %1 s").arg(analysis()->expectedSeconds(GameAnalysis::Fast))));
    QCOMPARE(analysis()->level(), GameAnalysis::Fast);
    QVERIFY(!app_->itemWithText("Stockfish")); // There is only one.
    QQuickItem *reset = app_->itemWithText("Analyse zurücksetzen");
    reset->forceActiveFocus(Qt::TabFocusReason); // scrolls there
    press(Qt::Key_Space);
    QVERIFY(settings()->showsBar());
    QCOMPARE(settings()->lineCount(), 2);
    QCOMPARE(analysis()->level(), GameAnalysis::Normal);
    press(Qt::Key_Escape);
    QCOMPARE(app_->window()->property("view").toString(), "analysis");
}

void TestAnalysisView::choiceOfTheEngine()
{
    // Never becomes ready
    class Downloading : public Engine
    {
    public:
        void start() override { setStarting(); }
        void beginSearch(SearchId, const Position &, const SearchLimit &) override {}
        void endSearch() override {}
    };
    Engine *engine = nullptr;
    AppWindow browser(AppWindow::withoutInternet(),
                      {.variants = {{"lite", 7'300'000}, {"full", 110'000'000}}, .create = [&](const QString &) {
                           auto downloading = std::make_unique<Downloading>();
                           engine = downloading.get();
                           return downloading;
                       }});
    QVERIFY(browser.open({375, 812}));
    browser.load(kFinished);
    QTest::keyClick(browser.window(), Qt::Key_A);
    QVERIFY(engine);
    emit engine->loading(3, 4);
    browser.window()->grabWindow();
    QVERIFY(browser.itemWithText("Stockfish wird geladen, 75 %"));
    browser.window()->setProperty("view", "analysisSettings");
    browser.window()->grabWindow();
    QVERIFY(browser.itemWithText("Stockfish wird geladen, 75 %"));
    QQuickItem *full = browser.itemWithText("Vollständig, spielt stärker (Download 110 MB)");
    QVERIFY(full);
    full->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(browser.window(), Qt::Key_Space);
    QCOMPARE(browser.singleton<AnalysisSettings>("AnalysisSettings")->engine(), "full");
    QVERIFY2(browser.errors().isEmpty(), qPrintable(browser.errors().join('\n')));
    browser.singleton<AnalysisSettings>("AnalysisSettings")->reset();
}

void TestAnalysisView::everythingFits_data()
{
    QTest::addColumn<QSize>("size");
    for (const QSize size : {QSize(1360, 860), QSize(1121, 768), QSize(1024, 768), QSize(981, 700), QSize(768, 1024), QSize(980, 768),
                             QSize(375, 812), QSize(480, 640), QSize(360, 800), QSize(393, 852), QSize(412, 915), QSize(800, 360),
                             QSize(852, 393), QSize(915, 412), QSize(360, 640), QSize(812, 375)})
        QTest::addRow("%dx%d", size.width(), size.height()) << size;
}

void TestAnalysisView::everythingFits()
{
    QFETCH(QSize, size);
    // As in tst_layout: a bit wider than one of the widest fonts
    const QFont font = QGuiApplication::font();
    const QFont wide = wideFont();
    QGuiApplication::setFont(wide);
    const auto restore = qScopeGuard([&] {
        QGuiApplication::setFont(font);
        app_->appearance()->setTextSize(100);
    });
    analyze(kFinished, "mates");
    press(Qt::Key_V);
    app_->session()->goTo(analysis()->moves()->at(4).node);
    QQuickItem *page = app_->item("AnalysisPage");
    const QRectF window(QPointF(0, 0), QSizeF(size));

    // Large text leads to one of these four arrangements.
    const bool large = QList({QSize(1360, 860), QSize(375, 812), QSize(360, 640), QSize(812, 375)}).contains(size);
    for (const int textSize : large ? QList({100, 200}) : QList({100})) {
        app_->appearance()->setTextSize(textSize);
        for (const char *tab : {"moves", "lines", "overview", "settings"}) {
            const QByteArray where = QByteArray(tab) + ' ' + QByteArray::number(textSize);
            const bool settingsShown = qstrcmp(tab, "settings") == 0;
            app_->window()->setProperty("view", settingsShown ? "analysisSettings" : "analysis");
            app_->window()->setProperty("wantsOverview", qstrcmp(tab, "moves") != 0);
            page->setProperty("chosenTab", tab);
            app_->resize(size);

            if (QQuickItem *board = app_->item("Board")) {
                QVERIFY2(board->width() >= 200, where);
                QVERIFY2(settingsShown || size.width() >= 480 || textSize > 100 || size.height() < 800 || board->width() > size.width() - 24, where);
                QVERIFY2(window.contains(AppWindow::area(app_->item("BoardView"))), where);
                QVERIFY2(!AppWindow::area(app_->item("EvaluationBar")).intersects(AppWindow::area(board)), where);
            }
            QQuickItem *bar = app_->item("NavigationBar");
            const double bottom = bar->property("atBottom").toBool() ? AppWindow::area(bar).top() : size.height();
            if (QQuickItem *controls = app_->item("MoveControls")) {
                QVERIFY2(AppWindow::area(controls).bottom() <= bottom, where);
                for (QQuickItem *button : controls->childItems())
                    QVERIFY2(!button->isVisible() || (button->width() >= 44 && button->height() >= 44), where);
            }
            if (QQuickItem *moves = app_->item("MoveList"))
                QVERIFY2(moves->height() >= 24, where);

            QList<QQuickItem *> open{app_->window()->contentItem()};
            while (!open.isEmpty()) {
                QQuickItem *item = open.takeLast();
                if (!item->isVisible())
                    continue;
                open += item->childItems();
                const QString text = item->property("text").toString();
                if (text.isEmpty())
                    continue;
                const QRectF area = AppWindow::area(item);
                QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1, qPrintable(where + ": " + text));
                const QVariant contentWidth = item->property("contentWidth");
                QVERIFY2(!contentWidth.isValid() || contentWidth.toDouble() <= item->width() + 1, qPrintable(where) + (": " + describeWidth(item)));
                // Only variations and names of openings may be shortened, they are complete elsewhere.
                QVERIFY2(!item->property("truncated").toBool() || text.contains(". ") || text == analysis()->openingName(),
                         qPrintable(where + " cuts off: " + text));
            }
        }
    }
}

void TestAnalysisView::smallWindowsShowTheOverviewInsteadOfTheBoard()
{
    analyze(kFinished, "mates");
    app_->resize({360, 640});
    QVERIFY(!app_->item("PanelTabs"));
    // The last button, because the navigation has the same text
    app_->click(app_->item("MoveControls")->childItems().constLast());
    app_->window()->grabWindow();
    QVERIFY(!app_->item("Board"));
    QVERIFY(app_->item("GameOverview"));
    press(Qt::Key_Back);
    QVERIFY(app_->item("Board"));

    // A chosen move is shown on the board.
    app_->window()->setProperty("wantsOverview", true);
    app_->window()->grabWindow();
    app_->click(app_->item("EvaluationGraph"));
    QVERIFY(app_->item("Board"));
    QCOMPARE(analysis()->moves()->rowOf(app_->session()->currentNode()), 3);
}

void TestAnalysisView::smallWindowsShowTheBestMove()
{
    analyze(kFinished);
    for (const QSize size : {QSize(360, 640), QSize(480, 640)}) {
        app_->resize(size);
        app_->window()->setProperty("wantsOverview", true);
        app_->window()->grabWindow();
        QVERIFY(!app_->item("Board"));
        // Leads back to the board, where the arrow is.
        press(Qt::Key_B);
        app_->window()->setProperty("wantsOverview", true);
        app_->window()->grabWindow();
        QQuickItem *button = app_->itemWithText("Besten Zug zeigen");
        QVERIFY(button);
        app_->click(button);
        app_->window()->grabWindow();
        QVERIFY(app_->item("Board"));
        QCOMPARE(all("BoardArrow").size(), 2); // on the board and in the text that explains it
    }
}

void TestAnalysisView::draggingInTheGraphKeepsTheOverview()
{
    analyze(kFinished);
    app_->resize({360, 640});
    app_->window()->setProperty("wantsOverview", true);
    showTab("overview");
    QQuickItem *graph = app_->item("EvaluationGraph");
    QVERIFY(graph);
    const auto at = [&](double ply) { return graph->mapToScene({graph->width() * ply / 6, graph->height() / 2}).toPoint(); };
    const QList<QPoint> way{at(1), at(3), at(5)};
    QTest::mousePress(app_->window(), Qt::LeftButton, {}, way[0]);
    for (const QPoint &point : way) {
        QTest::mouseMove(app_->window(), point);
        app_->window()->grabWindow();
        QVERIFY(app_->item("EvaluationGraph"));
        QVERIFY(!app_->item("Board"));
    }
    QCOMPARE(analysis()->moves()->rowOf(app_->session()->currentNode()), 5);
    QTest::mouseRelease(app_->window(), Qt::LeftButton, {}, way[2]);
    app_->window()->grabWindow();
    QVERIFY(app_->item("Board"));
    QCOMPARE(analysis()->moves()->rowOf(app_->session()->currentNode()), 5);
}

void TestAnalysisView::staysUsable()
{
    analyzeForever(kFinished);
    press(Qt::Key_A);
    for (int step = 1; step <= 6; ++step) {
        press(Qt::Key_Right);
        QCOMPARE(app_->session()->currentNode(), analysis()->moves()->at(step).node);
    }
    app_->drag("b2", "b3");
    QCOMPARE(app_->session()->lastMove(), "4. b3");
    QCOMPARE(analysis()->state(), GameAnalysis::Running);
}

int main(int argc, char **argv)
{
    return runAppTest<TestAnalysisView>(argc, argv);
}
#include "tst_analysis_view.moc"
