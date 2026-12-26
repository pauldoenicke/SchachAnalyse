// SPDX-License-Identifier: GPL-3.0-or-later
// Coach, arrow for the best move and small board in the real window.
#include "engine_script.h"

#include "analysis/analysis_settings.h"
#include "analysis/game_analysis.h"
#include "analysis/move_preview.h"
#include "app_window.h"
#include "coach/best_move.h"
#include "coach/coach.h"
#include "tests/app/wide_font.h"

#include <QAccessible>
#include <QPointingDevice>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStyleHints>

namespace {

constexpr int kWeakMove = 18; // 9... b5 in the Opera Game
constexpr int kGoodMove = 19; // 10. Nxb5
// Every arrangement in its smallest size and in the usual ones. tst_layout and tst_analysis_view check more of them.
const QList<QSize> kSizes{{1360, 860}, {1121, 768}, {1024, 768}, {981, 700}, {768, 1024}, {480, 640}, {375, 812},
                          {360, 800}, {360, 640}, {812, 375}, {800, 360}};

} // namespace

class TestCoachView : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n'))); }

    void explainsWhyThereIsNoComment();
    void commentsOnTheMove();
    void playsTheBetterMove();
    void linksPlayTheirMoves();
    void textStaysWhileTheEngineThinks();
    void touchingNextToALinkCounts();
    void summaryLeadsToTheKeyMoment();
    void keyMovesInOrder();
    void onlyOwnMistakes();
    void keyMoveFromAVariation();
    void keyMoveByMouseTouchAndKeyboard();
    void saysWhyThereIsNoKeyMove();
    void keyMovesDuringTheAnalysis();
    void keyMoveInTheMenu();
    void noKeyMovesInOpenGames();
    void squaresOnlyWithTheText();

    void arrowAppearsByItself();
    void meaningFollowsTheClass();
    void noArrowBeforeTheClassIsKnown();
    void arrowNeverWithoutItsMeaning();
    void arrowIsRemembered();
    void arrowPointsToTheMove_data();
    void arrowPointsToTheMove();
    void noArrowAfterMate();
    void meaningsLookDifferent();
    void neverMoreThanTwoArrows();

    void previewByMouse();
    void previewWaitsOnlyAtFirst();
    void previewIgnoresPassingBy();
    void previewByTouch();
    void secondFingerEndsTheChoice();
    void scrollingShowsNoPreview();
    void previewByKeyboard();
    void keyboardStartsAgainInEveryPosition();
    void previewStaysWhileTheLineChanges();
    void linesStayWhenTheSearchEnds();
    void previewOfTheMoveList();
    void previewTurnsWithTheBoard();
    void previewStaysInside();
    void longLinesCanBeExpanded();
    void newGameEndsThePreview();

    void lockHidesEverything();
    void everythingFits();

private:
    template<typename T>
    T *singleton(const char *name) { return app_->singleton<T>(name); }
    GameAnalysis *analysis() { return singleton<GameAnalysis>("GameAnalysis"); }
    Coach *coach() { return singleton<Coach>("Coach"); }
    BestMove *bestMove() { return singleton<BestMove>("BestMove"); }
    MovePreview *preview() { return singleton<MovePreview>("MovePreview"); }

    QTest::QTouchEventSequence touch() { return QTest::touchEvent(app_->window(), finger_.get()); }
    void press(Qt::Key key, Qt::KeyboardModifiers modifiers = {}) { QTest::keyClick(app_->window(), key, modifiers); }
    void draw() { app_->window()->grabWindow(); }
    void moveMouse(const QPoint &point)
    {
        QTest::mouseMove(app_->window(), point);
        draw(); // The window looks for hovered items before it draws.
    }
    void setTab(const char *tab) { app_->item("AnalysisPage")->setProperty("chosenTab", tab); draw(); }

    void useScript(const EngineScript &script)
    {
        if (arguments_ == script.arguments())
            return; // Starting the engine again takes longer than most tests.
        arguments_ = script.arguments();
        analysis()->setLocked(true); // ends the engine, the next one starts with the new script
        analysis()->setLocked(false);
    }
    void analyze(const core::Game &game)
    {
        app_->session()->markSaved();
        app_->session()->setGame(game);
        analysis()->start();
        QVERIFY(AppWindow::waitUntil([this] { return analysis()->state() == GameAnalysis::Finished; }));
    }
    // The analyzed Opera Game with the position after so many half-moves on the board
    void showOpera(int ply)
    {
        useScript(operaScript_);
        analyze(opera_.game);
        goToPly(ply);
    }
    void goToPly(int ply)
    {
        app_->session()->goTo(static_cast<int>(app_->session()->game().mainLine()[ply]));
        QCoreApplication::processEvents();
        draw();
    }
    void openAnalysisMenu()
    {
        auto *menu = app_->window()->property("menuBar").value<QObject *>()->property("analysisMenu").value<QObject *>();
        QMetaObject::invokeMethod(menu, "open");
        QTRY_VERIFY(menu->property("opened").toBool());
        draw();
    }
    int shownPly()
    {
        const std::vector<core::Game::NodeId> &line = app_->session()->game().mainLine();
        const auto found = std::ranges::find(line, static_cast<core::Game::NodeId>(app_->session()->currentNode()));
        return found == line.end() ? -1 : static_cast<int>(found - line.begin());
    }
    QString keyMoveProblem()
    {
        return allIn(app_->window()->contentItem(), "CoachButtons").value(0)->property("keyMove").value<QObject *>()->property("problem").toString();
    }
    QQuickItem *disabledButton(const QString &text)
    {
        for (QQuickItem *item : app_->window()->findChildren<QQuickItem *>()) {
            if (item->isVisible() && !item->isEnabled() && textOf(item) == text)
                return item;
        }
        return nullptr;
    }
    // Shown in the overlay of the window
    QString tooltip()
    {
        for (const QObject *object : app_->window()->findChildren<QObject *>()) {
            if (QString::fromLatin1(object->metaObject()->className()).contains("ToolTip") && object->property("visible").toBool())
                return object->property("text").toString();
        }
        return {};
    }
    void showLines()
    {
        analysis()->setFollowsBoard(true);
        setTab("lines");
        QVERIFY(AppWindow::waitUntil([this] { return analysis()->position().complete && !analysis()->position().lines.isEmpty(); }));
        draw();
    }

    // Every visible and enabled item of this type inside of the root
    static QList<QQuickItem *> allIn(QQuickItem *root, const QString &type)
    {
        QList<QQuickItem *> found;
        if (!root || !root->isVisible() || !root->isEnabled())
            return found;
        if (QString::fromLatin1(root->metaObject()->className()).startsWith(type + "_QML"))
            found << root;
        for (QQuickItem *child : root->childItems())
            found += allIn(child, type);
        return found;
    }
    QPoint nextTo(QQuickItem *link);
    QList<QQuickItem *> links() { return allIn(app_->item("CoachBubble"), "MoveLink"); }
    // The moves of the engine that are in view
    QList<QQuickItem *> lineMoves() { return allIn(allIn(app_->item("EngineLines"), "EngineLine").value(0), "PreviewButton"); }
    QList<QQuickItem *> arrows() { return allIn(app_->item("Board"), "BoardArrow"); }
    static QByteArray describe(const QSize &size, int textSize)
    {
        return QByteArray::number(size.width()) + 'x' + QByteArray::number(size.height()) + ' ' + QByteArray::number(textSize) + '%';
    }
    static QString textOf(const QQuickItem *item) { return item->property("text").toString(); }
    QString previewed() { return QString::fromStdString(preview()->board()->position().fen()); }
    // Position after so many moves of a path
    QString after(const MovePath &path)
    {
        const core::Game &game = app_->session()->game();
        core::Position position = game.node(static_cast<std::size_t>(path.node)).position;
        const std::vector<core::Move> moves = path.movesIn(game);
        for (int i = 0; i < path.count; ++i)
            position = *position.after(moves[static_cast<std::size_t>(i)]);
        return QString::fromStdString(position.fen());
    }
    static MovePath pathOf(const QQuickItem *move) { return move->property("path").value<MovePath>(); }
    // Where the arrow begins and ends on the screen
    QPair<QPointF, QPointF> endsOf(QQuickItem *arrow)
    {
        const auto outline = arrow->property("outline").value<QList<QPointF>>();
        const double size = arrow->property("squareSize").toDouble();
        // The outline is symmetrical: it begins and ends at the start, the tip is in the middle.
        const QPointF start = (outline.first() + outline.at(outline.size() - 2)) / 2;
        return {arrow->mapToScene(start * size), arrow->mapToScene(outline.at((outline.size() - 1) / 2) * size)};
    }

    // Do all texts and controls fit, no matter what the coach says?
    void checkSpace(const QSize &size, int textSize);
    void checkButtons(const QByteArray &where);

    AnalyzedGame opera_ = readAnalyzedGame("opera");
    EngineScript operaScript_;
    QStringList arguments_;
    std::unique_ptr<QPointingDevice> finger_{QTest::createTouchDevice()};
    std::unique_ptr<AppWindow> app_;
};

void TestCoachView::initTestCase()
{
    operaScript_.add(opera_);
    // Less waiting for a finger that rests
    QGuiApplication::styleHints()->setMousePressAndHoldInterval(80);
    app_ = std::make_unique<AppWindow>(AppWindow::withoutInternet(), engineProgram(TEST_ENGINE, [this] { return arguments_; }));
    QVERIFY(app_->open());
}

void TestCoachView::init()
{
    app_->resize({1360, 860});
    QTest::mouseMove(app_->window(), {5, 850});
    analysis()->setLocked(false);
    analysis()->setFollowsBoard(false);
    singleton<AnalysisSettings>("AnalysisSettings")->reset();
    bestMove()->setShown(true);
    app_->startOver();
    if (app_->item("Board")->property("flipped").toBool())
        press(Qt::Key_F);
    app_->window()->setProperty("view", "analysis");
    app_->window()->setProperty("wantsOverview", false);
    QVERIFY(app_->open());
    if (app_->window()->activeFocusItem())
        app_->window()->activeFocusItem()->setFocus(false);
    setTab("coach");
}

void TestCoachView::explainsWhyThereIsNoComment()
{
    const auto says = [this](const QString &begin) {
        draw();
        for (QQuickItem *text : app_->item("CoachBubble")->findChildren<QQuickItem *>()) {
            if (text->isVisible() && textOf(text).startsWith(begin))
                return true;
        }
        return false;
    };
    useScript(operaScript_);
    app_->session()->setGame(opera_.game);
    QVERIFY(says("Diese Partie ist noch nicht analysiert."));
    goToPly(4);
    QVERIFY(says("Dieser Zug ist noch nicht analysiert. Nach der Analyse"));
    app_->session()->exploreLine({"a2a3"});
    QCoreApplication::processEvents();
    QVERIFY(says("Dieser Zug kommt in der Partie nicht vor"));
    app_->session()->returnToGame();
    // The button of the coach starts the analysis, and there is only one.
    app_->click(app_->itemWithText("Partie analysieren"));
    QVERIFY(AppWindow::waitUntil([this] { return analysis()->state() == GameAnalysis::Finished; }));
    QVERIFY(says(coach()->comment().text));
    app_->session()->goToStart();
    QCoreApplication::processEvents();
    QVERIFY(says("Das ist der Anfang der Partie."));

    // Rule T6
    app_->session()->markSaved();
    app_->load("1. e4 e5 2. Nf3 Nc6 *");
    QVERIFY(says("Den Coach gibt es nur für beendete Partien. Diese Partie ist noch offen"));
    app_->load("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1");
    QVERIFY(says("Den Coach gibt es nur für beendete Partien. Das hier ist eine einzelne Stellung"));

    // While the engine never comes to an end
    arguments_ = {"ignores-time"};
    analysis()->setLocked(true);
    analysis()->setLocked(false);
    app_->session()->setGame(core::readPgn("1. h4 h5 1-0").games.front());
    press(Qt::Key_Right);
    analysis()->start();
    QVERIFY(says("Dieser Zug wird noch analysiert."));
    analysis()->pause();
    QVERIFY(says("Dieser Zug ist noch nicht analysiert. Setze die Analyse fort"));
}

void TestCoachView::commentsOnTheMove()
{
    showOpera(kWeakMove);
    QCOMPARE(coach()->state(), Coach::Ready);
    QVERIFY(app_->itemWithText("9… b5 – Fehler"));
    QVERIFY(app_->itemWithText(coach()->comment().text));
    QCOMPARE(allIn(app_->item("CoachPanel"), "ClassIcon").constFirst()->property("moveClass").toInt(), int(MoveEvaluation::Mistake));
    // The controls below stay where they are, no matter how long the text is.
    const double controls = AppWindow::area(app_->item("MoveControls")).top();
    for (int ply = 0; ply < static_cast<int>(opera_.evaluations.size()); ++ply) {
        goToPly(ply);
        QCOMPARE(AppWindow::area(app_->item("MoveControls")).top(), controls);
    }
}

void TestCoachView::playsTheBetterMove()
{
    showOpera(kWeakMove);
    const QString better = bestMove()->text().section(u' ', -1);
    app_->click(app_->itemWithText("Besseren Zug zeigen"));
    QCoreApplication::processEvents();
    draw();
    const GameSession *session = app_->session();
    QCOMPARE(session->lastMove(), "9… " + better);
    QCOMPARE(coach()->state(), Coach::TriedOut);
    QVERIFY(session->isModified());
    // The rest of the line follows.
    press(Qt::Key_Right);
    QVERIFY(!session->game().node(static_cast<std::size_t>(session->currentNode())).played);
    QCOMPARE(session->game().mainLine().size(), opera_.game.mainLine().size());
    app_->click(app_->itemWithText("Zurück zur Partie"));
    QCOMPARE(session->currentNode(), static_cast<int>(opera_.game.mainLine()[kWeakMove]));
    // There is nothing better than a brilliant move.
    goToPly(kGoodMove);
    QVERIFY(!app_->itemWithText("Besseren Zug zeigen"));
}

void TestCoachView::linksPlayTheirMoves()
{
    showOpera(kWeakMove);
    const qsizetype count = links().size();
    QVERIFY(count >= 3);
    for (qsizetype i = 0; i < count; ++i) {
        goToPly(kWeakMove);
        QQuickItem *link = links().at(i);
        const QString name = textOf(link);
        const QString expected = after(pathOf(link));
        QVERIFY(coach()->comment().text.contains(name));
        app_->click(link);
        QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);
        QVERIFY(app_->session()->lastMove().endsWith(' ' + name));
    }
}

void TestCoachView::textStaysWhileTheEngineThinks()
{
    showOpera(kWeakMove);
    const QList<QQuickItem *> before = links();
    preview()->show(before.constFirst());
    QSignalSpy changes(coach(), &Coach::changed);
    emit analysis()->positionChanged();
    emit analysis()->progressChanged();
    draw();
    QCOMPARE(changes.size(), 0);
    QCOMPARE(links(), before);
    QCOMPARE(preview()->source(), before.constFirst());
}

// A point outside of the move with no other one as close, wherever the font wraps the lines. Null if there is none.
QPoint TestCoachView::nextTo(QQuickItem *link)
{
    const auto width = [](QQuickItem *item) { return item->width() - 2 * item->property("fingerMargin").toDouble(); };
    const auto distance = [&](QQuickItem *item, const QPointF &point) {
        const QPointF way = AppWindow::area(item).center() - point;
        return qMax(qAbs(way.y()), qAbs(way.x()) - width(item) / 2);
    };
    const int side = qCeil(width(link) / 2) + 6;
    const QRectF text = AppWindow::area(allIn(app_->item("CoachBubble"), "CoachText").constFirst());
    for (const QPoint offset : {QPoint(0, 14), QPoint(0, -14), QPoint(side, 0), QPoint(-side, 0)}) {
        const QPoint point = AppWindow::area(link).center().toPoint() + offset;
        const auto closer = [&](QQuickItem *other) { return other != link && distance(other, point) < distance(link, point) + 2; };
        if (text.contains(point) && std::ranges::none_of(links(), closer))
            return point;
    }
    return {};
}

void TestCoachView::touchingNextToALinkCounts()
{
    showOpera(kWeakMove);
    QQuickItem *link = links().constFirst();
    const QString board = app_->board();
    const QString expected = after(pathOf(link));
    const QPoint beside = nextTo(link);
    QVERIFY(!beside.isNull());
    // A finger that rests there shows the move and chooses among the others, as it does on the move itself.
    touch().press(0, beside);
    QTRY_COMPARE(preview()->source(), link);
    const QPoint besideSecond = nextTo(links().at(1));
    QVERIFY(!besideSecond.isNull());
    touch().move(0, besideSecond);
    QCOMPARE(preview()->source(), links().at(1));
    touch().move(0, beside);
    touch().release(0, beside);
    QVERIFY(!preview()->source());
    QCOMPARE(app_->board(), board);
    // The mouse has to be on the move.
    moveMouse(beside);
    app_->window()->requestActivate();
    QTest::mouseClick(app_->window(), Qt::LeftButton, {}, beside);
    QCOMPARE(app_->board(), board);

    touch().press(0, beside);
    touch().release(0, beside);
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);
}

void TestCoachView::summaryLeadsToTheKeyMoment()
{
    showOpera(0);
    setTab("overview");
    QVERIFY(coach()->summary().startsWith("Der entscheidende Moment war 9… b5"));
    QVERIFY(app_->itemWithText(coach()->summary()));
    app_->click(allIn(app_->item("GameOverview"), "MoveLink").constFirst());
    QCOMPARE(app_->session()->currentNode(), static_cast<int>(opera_.game.mainLine()[kWeakMove]));
    QVERIFY(!app_->session()->isModified());
}

void TestCoachView::keyMovesInOrder()
{
    showOpera(0);
    const auto isKey = [](MoveEvaluation::Class moveClass) {
        return moveClass == MoveEvaluation::Brilliant || moveClass == MoveEvaluation::Great || moveClass >= MoveEvaluation::Inaccuracy;
    };
    QList<int> expected;
    QSet<MoveEvaluation::Class> seen;
    for (int ply = 1; ply < static_cast<int>(opera_.evaluations.size()); ++ply) {
        const MoveEvaluation::Class moveClass = analysis()->moves()->at(ply).moveClass;
        if (!isKey(moveClass))
            continue;
        expected << ply;
        seen << moveClass;
    }
    QVERIFY(expected.size() > 3 && seen.contains(MoveEvaluation::Brilliant) && seen.contains(MoveEvaluation::Mistake));
    expected << expected.constFirst(); // starts again
    for (const int ply : expected) {
        press(Qt::Key_N);
        QCOMPARE(shownPly(), ply);
    }
    QVERIFY(!app_->session()->isModified());
}

void TestCoachView::onlyOwnMistakes()
{
    showOpera(0);
    app_->window()->setProperty("view", "analysisSettings");
    draw();
    app_->itemWithText("Nur eigene Fehler")->forceActiveFocus(Qt::TabFocusReason); // scrolls there
    app_->click(app_->itemWithText("Nur eigene Fehler"));
    app_->window()->setProperty("view", "analysis");
    const auto weak = [this](int side) {
        QList<int> plies;
        for (int ply = side + 1; ply < static_cast<int>(opera_.evaluations.size()); ply += 2) {
            if (analysis()->moves()->at(ply).moveClass >= MoveEvaluation::Inaccuracy)
                plies << ply;
        }
        return plies;
    };
    // Morphy played without a mistake.
    QVERIFY(weak(0).isEmpty() && weak(1).size() > 1);
    press(Qt::Key_N);
    QCOMPARE(shownPly(), 0);
    QCOMPARE(keyMoveProblem(), "Weiß hat keinen schwachen Zug gemacht.");
    press(Qt::Key_F);
    for (const int ply : weak(1) + weak(1)) {
        press(Qt::Key_N);
        QCOMPARE(shownPly(), ply);
    }
    {
        AppWindow restarted;
        QVERIFY(restarted.singleton<AnalysisSettings>("AnalysisSettings")->onlyOwnMistakes());
    }
    singleton<AnalysisSettings>("AnalysisSettings")->reset();
    AppWindow restarted;
    QVERIFY(!restarted.singleton<AnalysisSettings>("AnalysisSettings")->onlyOwnMistakes());
}

// Continues behind the move of the game that was shown last, so no mistake is skipped and none is shown twice.
void TestCoachView::keyMoveFromAVariation()
{
    showOpera(kWeakMove);
    app_->click(app_->itemWithText("Besseren Zug zeigen"));
    QCOMPARE(shownPly(), -1);
    press(Qt::Key_N);
    QCOMPARE(shownPly(), kGoodMove); // and not the mistake again
    // Deeper in the same variation
    goToPly(kWeakMove);
    app_->click(app_->itemWithText("Besseren Zug zeigen"));
    press(Qt::Key_Right);
    press(Qt::Key_Right);
    press(Qt::Key_N);
    QCOMPARE(shownPly(), kGoodMove);
    // The better move was tried out before the mistake was shown.
    goToPly(kWeakMove - 1);
    app_->session()->exploreLine({"e8d8"});
    QCOMPARE(shownPly(), -1);
    press(Qt::Key_N);
    QCOMPARE(shownPly(), kWeakMove);
    // Two moves before the mistake, it is still ahead.
    goToPly(kWeakMove - 2);
    app_->session()->exploreLine({"a2a3"});
    press(Qt::Key_N);
    QCOMPARE(shownPly(), kWeakMove);
    // Instead of the last move, which is not a key move, the search starts again at the beginning.
    const int last = static_cast<int>(opera_.evaluations.size()) - 1;
    goToPly(0);
    press(Qt::Key_N);
    const int first = shownPly();
    goToPly(last - 1);
    app_->session()->exploreLine({"a2a3"});
    press(Qt::Key_N);
    QCOMPARE(shownPly(), first);
}

void TestCoachView::keyMoveByMouseTouchAndKeyboard()
{
    for (const QSize size : {QSize(1360, 860), QSize(375, 812)}) {
        app_->resize(size);
        showOpera(kWeakMove);
        const auto button = [this] {
            draw();
            return app_->itemWithText("Nächster Schlüsselzug");
        };
        app_->click(button());
        QCOMPARE(shownPly(), kGoodMove);
        goToPly(kWeakMove);
        const QPoint point = AppWindow::center(button());
        touch().press(0, point);
        touch().release(0, point);
        QCOMPARE(shownPly(), kGoodMove);
        goToPly(kWeakMove);
        button()->forceActiveFocus(Qt::TabFocusReason);
        press(Qt::Key_Space);
        QCOMPARE(shownPly(), kGoodMove);
    }
}

void TestCoachView::saysWhyThereIsNoKeyMove()
{
    QAccessible::setActive(true);
    const auto restore = qScopeGuard([] { QAccessible::setActive(false); });
    // Every move is the choice of the engine, in the second script except for 1... h6.
    const core::Game game = core::readPgn("1. h3 h6 2. a3 a6 1-0").games.front();
    EngineScript quiet;
    const char *moves[] = {"h2h3", "h7h6", "a2a3", "a7a6"};
    for (std::size_t ply = 0; ply < 5; ++ply)
        quiet.add(game, ply, 0, ply < 4 ? moves[ply] : "e2e4");
    EngineScript single;
    for (std::size_t ply = 0; ply < 5; ++ply)
        single.add(game, ply, ply < 2 ? 0 : 500, ply == 1 ? "e7e5" : ply < 4 ? moves[ply] : "e2e4");

    useScript(quiet);
    app_->session()->setGame(game);
    draw();
    const auto check = [this](const QString &problem, const QString &brief) {
        QCOMPARE(keyMoveProblem(), problem);
        const int before = app_->session()->currentNode();
        press(Qt::Key_N);
        QCOMPARE(app_->session()->currentNode(), before);
        // For a finger on the button, for the mouse only as a tooltip
        app_->resize({1360, 860});
        QQuickItem *button = disabledButton("Nächster Schlüsselzug");
        QVERIFY(button);
        QCOMPARE(QAccessible::queryAccessibleInterface(button)->text(QAccessible::Description), problem);
        QVERIFY(!disabledButton(problem));
        app_->resize({375, 812});
        button = disabledButton(brief);
        QVERIFY(button);
        QCOMPARE(QAccessible::queryAccessibleInterface(button)->text(QAccessible::Name), "Nächster Schlüsselzug");
        QCOMPARE(QAccessible::queryAccessibleInterface(button)->text(QAccessible::Description), problem);
        app_->resize({1360, 860});
    };
    const QString first = "Schlüsselzüge gibt es erst nach der Analyse.";
    check(first, "Erst nach der Analyse");
    moveMouse(AppWindow::center(disabledButton("Nächster Schlüsselzug")));
    QTRY_COMPARE(tooltip(), first);
    moveMouse({5, 850});
    QTRY_VERIFY(tooltip().isEmpty());
    analyze(game);
    check("Diese Partie hat keinen Schlüsselzug.", "Kein Schlüsselzug");
    useScript(single);
    analyze(game);
    press(Qt::Key_N);
    QCOMPARE(shownPly(), 2);
    draw();
    check("Das ist der einzige Schlüsselzug dieser Partie.", "Einziger Schlüsselzug");
}

void TestCoachView::keyMovesDuringTheAnalysis()
{
    EngineScript script;
    script.add(opera_);
    script.add(core::readPgn("1. h3 1-0").games.front(), 1, 0, "h7h5"); // another script, so that nothing is remembered
    singleton<AnalysisSettings>("AnalysisSettings")->setThreads(1); // one engine and a known order
    useScript(script);
    app_->session()->setGame(opera_.game);
    const auto stop = connect(analysis(), &GameAnalysis::progressChanged, this, [this] {
        if (analysis()->evaluatedCount() == static_cast<int>(opera_.evaluations.size()) - kWeakMove + 3)
            analysis()->pause();
    });
    analysis()->start();
    QVERIFY(AppWindow::waitUntil([this] { return analysis()->state() == GameAnalysis::Paused; }));
    disconnect(stop);
    // The analysis runs backwards.
    press(Qt::Key_N);
    QCOMPARE(shownPly(), kWeakMove);
}

void TestCoachView::keyMoveInTheMenu()
{
    showOpera(kWeakMove);
    openAnalysisMenu();
    const auto offered = [this] {
        QQuickItem *found = nullptr;
        for (QQuickItem *item : allIn(app_->window()->contentItem(), "AppMenuItem")) {
            if (textOf(item) == "Nächster Schlüsselzug")
                found = item;
        }
        return found;
    };
    QVERIFY(offered());
    app_->click(offered());
    QCOMPARE(shownPly(), kGoodMove);
    app_->session()->markSaved();
    app_->load("1. f3 e5 2. g4 *");
    openAnalysisMenu();
    QVERIFY(allIn(app_->window()->contentItem(), "AppMenuItem").size() > 3);
    QVERIFY(!offered());
    press(Qt::Key_Escape);
}

void TestCoachView::noKeyMovesInOpenGames()
{
    for (const char *text : {"1. f3 e5 2. g4 *", "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"}) {
        app_->load(text);
        app_->session()->goToEnd();
        const int node = app_->session()->currentNode();
        for (const QSize size : {QSize(1360, 860), QSize(375, 812)}) {
            app_->resize(size);
            QVERIFY(!disabledButton("Nächster Schlüsselzug") && !app_->itemWithText("Nächster Schlüsselzug"));
            press(Qt::Key_N);
            QCOMPARE(app_->session()->currentNode(), node);
        }
    }
}

void TestCoachView::squaresOnlyWithTheText()
{
    showOpera(6); // 3... Bg4 pins the knight.
    const auto marked = [this] {
        QList<int> squares;
        for (const QQuickItem *square : allIn(app_->item("Board"), "BoardSquare")) {
            if (square->property("hint").toBool())
                squares << square->property("index").toInt();
        }
        return squares;
    };
    // Without the square of the last move, which has a color of its own
    QCOMPARE(marked(), (QList<int>{3, 21}));
    app_->click("f3"); // Its possible squares matter more now.
    QVERIFY(marked().isEmpty());
    app_->resize({375, 812});
    QCOMPARE(app_->session()->board()->selected(), 21);
    app_->session()->board()->select(-1);
    QCOMPARE(marked().size(), 2);
    setTab("moves");
    QVERIFY(marked().isEmpty());
    QCOMPARE(arrows().size(), 1);
}

void TestCoachView::arrowAppearsByItself()
{
    QCOMPARE(arrows().size(), 0);
    showOpera(kWeakMove);
    QCOMPARE(bestMove()->kind(), BestMove::Instead);
    QCOMPARE(bestMove()->from(), 60); // the king on e8
    QCOMPARE(bestMove()->text(), "Besser war Kd8");
    QVERIFY(coach()->comment().text.contains("Besser war Kd8"));
    QVERIFY(app_->itemWithText(bestMove()->text()));
    goToPly(kGoodMove);
    QCOMPARE(bestMove()->kind(), BestMove::Continuation);
    QCOMPARE(bestMove()->text(), "Am besten ist Db4+");
    QVERIFY(app_->itemWithText(bestMove()->text()));
    // In a line of the user
    goToPly(0);
    app_->session()->exploreLine({"h2h3"});
    QCoreApplication::processEvents();
    QVERIFY(AppWindow::waitUntil([this] { return analysis()->position().complete; }));
    QCOMPARE(bestMove()->kind(), BestMove::None); // The move of the test engine is illegal here.
    app_->session()->goToStart();
    app_->session()->exploreLine({"e2e4"});
    QCoreApplication::processEvents();
    QCOMPARE(bestMove()->kind(), BestMove::Continuation);
}

// Arrow, note and button agree in every class.
void TestCoachView::meaningFollowsTheClass()
{
    QSet<MoveEvaluation::Class> seen;
    for (const char *name : {"byrne_fischer"}) {
        const AnalyzedGame analyzed = readAnalyzedGame(name);
        EngineScript script;
        script.add(analyzed);
        useScript(script);
        analyze(analyzed.game);
        for (int ply = 1; ply < static_cast<int>(analyzed.evaluations.size()); ++ply) {
            app_->session()->goTo(static_cast<int>(analyzed.game.mainLine()[ply]));
            QCoreApplication::processEvents();
            const MoveEvaluation move = analysis()->moves()->at(ply);
            seen << move.moveClass;
            const bool instead = move.moveClass >= MoveEvaluation::Good;
            QVERIFY(instead || move.moveClass == MoveEvaluation::Theory || move.loss <= 0.02);
            QCOMPARE(bestMove()->kind() == BestMove::Instead, instead);
            QCOMPARE(bestMove()->text().startsWith("Besser war "), instead);
            QCOMPARE(app_->itemWithText("Besseren Zug zeigen") != nullptr, instead);
        }
    }
    for (int moveClass = MoveEvaluation::Theory; moveClass <= MoveEvaluation::Mistake; ++moveClass)
        QVERIFY2(seen.contains(static_cast<MoveEvaluation::Class>(moveClass)), QByteArray::number(moveClass));
}

void TestCoachView::noArrowBeforeTheClassIsKnown()
{
    EngineScript script;
    script.add(opera_);
    script.add(core::readPgn("1. h4 1-0").games.front(), 1, 0, "h7h5"); // another script, so that nothing is remembered
    singleton<AnalysisSettings>("AnalysisSettings")->setThreads(1); // one engine and a known order
    useScript(script);
    app_->session()->setGame(opera_.game);
    goToPly(kWeakMove);
    int waited = 0;
    QList<BestMove::Kind> kinds;
    const auto watch = connect(analysis(), &GameAnalysis::progressChanged, this, [&] {
        kinds << bestMove()->kind();
        waited += analysis()->position().complete && analysis()->moves()->at(kWeakMove).moveClass == MoveEvaluation::Unrated;
    });
    analysis()->start();
    QVERIFY(AppWindow::waitUntil([this] { return analysis()->state() == GameAnalysis::Finished; }));
    disconnect(watch);
    QVERIFY(waited > 3); // The position on the board comes first, the one before it much later.
    QVERIFY(!kinds.contains(BestMove::Continuation));
    QCOMPARE(bestMove()->kind(), BestMove::Instead);
}

// Rule B2: the fill of the arrow alone is not enough.
void TestCoachView::arrowNeverWithoutItsMeaning()
{
    showOpera(kWeakMove);
    const auto restore = qScopeGuard([this] { app_->appearance()->setTextSize(100); });
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : {QSize(360, 640), QSize(480, 640), QSize(375, 812), QSize(812, 375), QSize(1024, 768)}) {
            app_->resize(size);
            // In the smallest windows, it depends on the font whether large text leaves space for it.
            const bool certainlyFits = textSize == 100 || (size != QSize(360, 640) && size != QSize(480, 640));
            for (const char *tab : {"moves", "coach", "lines", "overview"}) {
                const QByteArray where = describe(size, textSize) + ' ' + tab;
                setTab(tab);
                QQuickItem *note = app_->item("BestMoveNote");
                QVERIFY2(note || !certainlyFits, where);
                QVERIFY2(arrows().isEmpty() == (note == nullptr), where);
                if (QQuickItem *list = app_->item("MoveList"))
                    QVERIFY2(list->height() >= 44, where);
                if (!note)
                    continue;
                QCOMPARE(textOf(allIn(note, "CoachText").value(0)), "Besser war Kd8");
                const QRectF area = AppWindow::area(note);
                QVERIFY2(QRectF(QPointF(0, 0), QSizeF(size)).contains(area), where);
                for (const char *other : {"MoveList", "MoveControls", "BoardView"}) {
                    if (QQuickItem *item = app_->item(other))
                        QVERIFY2(!AppWindow::area(item).intersects(area), where + ' ' + other);
                }
            }
            const double board = app_->item("Board")->width();
            bestMove()->setShown(false);
            draw();
            QVERIFY2(app_->item("Board")->width() == board, describe(size, textSize));
            bestMove()->setShown(true);
        }
    }
}

void TestCoachView::arrowIsRemembered()
{
    showOpera(kGoodMove);
    QCOMPARE(arrows().size(), 1);
    press(Qt::Key_B);
    QCOMPARE(arrows().size(), 0);
    QVERIFY(!app_->itemWithText(bestMove()->text()));
    {
        AppWindow restarted;
        QVERIFY(!restarted.singleton<BestMove>("BestMove")->isShown());
    }
    // Also for the next game
    analyze(opera_.game);
    draw();
    QCOMPARE(arrows().size(), 0);
    app_->click(app_->itemWithText("Besten Zug zeigen"));
    QCOMPARE(arrows().size(), 1);
    AppWindow restarted;
    QVERIFY(restarted.singleton<BestMove>("BestMove")->isShown());
}

void TestCoachView::arrowPointsToTheMove_data()
{
    QTest::addColumn<QByteArray>("pgn");
    QTest::addColumn<QByteArray>("best"); // instead of the last move
    QTest::addColumn<QByteArray>("from");
    QTest::addColumn<QByteArray>("to");
    QTest::addColumn<QString>("name");
    QTest::newRow("castling") << QByteArray("1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. a4 1-0") << QByteArray("e1g1") << QByteArray("e1") << QByteArray("g1") << "O-O";
    QTest::newRow("en passant") << QByteArray("1. e4 a6 2. e5 d5 3. a4 1-0") << QByteArray("e5d6") << QByteArray("e5") << QByteArray("d6") << "exd6";
    QTest::newRow("promotion") << QByteArray("[FEN \"8/P6k/8/8/8/8/8/K7 w - - 0 1\"]\n\n1. Kb1 1-0") << QByteArray("a7a8n") << QByteArray("a7") << QByteArray("a8") << "a8=S";
    QTest::newRow("mate") << QByteArray("1. f3 e5 2. g4 a6 1-0") << QByteArray("d8h4") << QByteArray("d8") << QByteArray("h4") << "Dh4#";
}

void TestCoachView::arrowPointsToTheMove()
{
    QFETCH(QByteArray, pgn);
    QFETCH(QByteArray, best);
    QFETCH(QByteArray, from);
    QFETCH(QByteArray, to);
    QFETCH(QString, name);
    const core::Game game = core::readPgn(pgn.toStdString()).games.front();
    const std::size_t last = game.mainLine().size() - 1;
    const bool white = game.node(game.mainLine()[last - 1]).position.sideToMove() == core::Color::White;
    EngineScript script;
    for (std::size_t ply = 0; ply < last; ++ply)
        script.add(game, ply, white ? 600 : -600, ply == last - 1 ? best.constData() : core::writeUci(*game.node(game.mainLine()[ply + 1]).move).c_str());
    // The best reply is any legal move.
    script.add(game, last, white ? -600 : 600, core::writeUci(game.node(game.mainLine()[last]).position.legalMoves().front()).c_str());
    useScript(script);
    analyze(game);
    for (const std::size_t ply : {last, last - 1}) {
        goToPly(static_cast<int>(ply));
        QCOMPARE(bestMove()->kind(), ply == last ? BestMove::Instead : BestMove::Continuation);
        QCOMPARE(bestMove()->text(), (ply == last ? "Besser war " : "Am besten ist ") + name);
        for (int turn = 0; turn < 2; ++turn) {
            const auto [start, tip] = endsOf(arrows().constLast());
            const double size = app_->item("Board")->property("squareSize").toDouble();
            QVERIFY(QLineF(tip, app_->square(to)).length() < 2);
            QVERIFY(QLineF(start, app_->square(from)).length() < size / 2);
            press(Qt::Key_F);
            draw();
        }
        // The note plays exactly this move, with the right piece.
        QQuickItem *link = allIn(app_->item("BestMoveNote"), "MoveLink").constFirst();
        QCOMPARE(textOf(link), name);
        app_->click(link);
        QCOMPARE(QString::fromStdString(core::writeUci(*app_->session()->game().node(static_cast<std::size_t>(app_->session()->currentNode())).move)), QString(best));
    }
}

void TestCoachView::noArrowAfterMate()
{
    showOpera(33);
    QCOMPARE(bestMove()->kind(), BestMove::None);
    QCOMPARE(allIn(app_->item("BestMoveNote"), "BestMoveNote").size(), 0);
}

void TestCoachView::meaningsLookDifferent()
{
    showOpera(kWeakMove);
    const auto fill = [this] { return arrows().constLast()->property("color").value<QColor>(); };
    const QColor instead = fill();
    goToPly(kGoodMove);
    const QColor next = fill();
    // Not only another color, but light against dark
    QVERIFY(instead.lightnessF() - next.lightnessF() > 0.4);
    // The user's own arrows have no frame.
    app_->drag("a2", "a4", Qt::RightButton);
    QCOMPARE(arrows().constLast()->property("line").value<QColor>().alpha(), 0);
}

void TestCoachView::neverMoreThanTwoArrows()
{
    showOpera(0);
    int both = 0;
    for (const bool shown : {true, false}) {
        bestMove()->setShown(shown);
        for (int ply = 0; ply < static_cast<int>(opera_.evaluations.size()); ++ply) {
            app_->session()->goTo(static_cast<int>(opera_.game.mainLine()[ply]));
            QCoreApplication::processEvents();
            QList<QPair<QPointF, QPointF>> ends;
            for (QQuickItem *arrow : arrows())
                ends << endsOf(arrow);
            QVERIFY(ends.size() <= 2);
            both += ends.size() == 2;
            QVERIFY(ends.size() < 2 || QLineF(ends[0].second, ends[1].second).length() > 2 || QLineF(ends[0].first, ends[1].first).length() > 2);
        }
    }
    QVERIFY(both > 5);
}

void TestCoachView::previewByMouse()
{
    showOpera(kGoodMove);
    showLines();
    const QString board = app_->board();
    const QList<QQuickItem *> moves = lineMoves();
    QVERIFY(moves.size() >= 3);
    moveMouse(AppWindow::center(moves[2]));
    QVERIFY(!app_->item("PreviewBoard"));
    QTRY_VERIFY(app_->item("PreviewBoard"));
    QCOMPARE(preview()->source(), moves[2]);
    QCOMPARE(previewed(), after(pathOf(moves[2])));
    QCOMPARE(allIn(app_->item("PreviewBoard"), "BoardSquare").size(), 64);
    // The last move is marked, as on the large board.
    int marked = 0;
    for (const QQuickItem *square : allIn(app_->item("PreviewBoard"), "BoardSquare"))
        marked += square->property("lastMove").toBool();
    QCOMPARE(marked, 2);
    QCOMPARE(app_->board(), board);

    moveMouse({5, 850});
    QTRY_VERIFY(!app_->item("PreviewBoard"));
    QCOMPARE(app_->board(), board);

    const QString expected = after(pathOf(moves[2]));
    app_->click(moves[2]);
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);
    QCoreApplication::processEvents();
    QVERIFY(!preview()->source());
}

void TestCoachView::previewWaitsOnlyAtFirst()
{
    showOpera(kGoodMove);
    showLines();
    const QList<QQuickItem *> moves = lineMoves();
    moveMouse(AppWindow::center(moves[0]));
    QTRY_COMPARE(preview()->source(), moves[0]);
    bool flickered = false;
    const auto watch = connect(preview(), &MovePreview::sourceChanged, this, [&] { flickered |= !preview()->source(); });
    for (QQuickItem *move : moves) {
        moveMouse(AppWindow::center(move));
        QCOMPARE(preview()->source(), move);
        QCOMPARE(previewed(), after(pathOf(move)));
    }
    disconnect(watch);
    QVERIFY(!flickered);
}

void TestCoachView::previewIgnoresPassingBy()
{
    showOpera(kGoodMove);
    showLines();
    QSignalSpy changes(preview(), &MovePreview::sourceChanged);
    for (int round = 0; round < 3; ++round) {
        for (QQuickItem *move : lineMoves())
            QTest::mouseMove(app_->window(), AppWindow::center(move));
    }
    moveMouse({5, 850});
    QTest::qWait(350);
    QCOMPARE(changes.size(), 0);
}

void TestCoachView::previewByTouch()
{
    app_->resize({375, 812});
    showOpera(kGoodMove);
    showLines();
    const QString board = app_->board();
    const QList<QQuickItem *> moves = lineMoves();
    QTest::touchEvent(app_->window(), finger_.get()).press(0, AppWindow::center(moves[0]));
    QTRY_COMPARE(preview()->source(), moves[0]);
    draw();
    // Along the line and back, also through the gap between two moves
    for (QQuickItem *move : {moves[1], moves[2], moves[1]}) {
        const QPoint target = AppWindow::center(move);
        QTest::touchEvent(app_->window(), finger_.get()).move(0, target);
        QCOMPARE(preview()->source(), move);
        QCOMPARE(previewed(), after(pathOf(move)));
    }
    // To the next line, which would scroll otherwise
    QQuickItem *below = allIn(app_->item("EngineLines"), "PreviewButton").constLast();
    QTest::touchEvent(app_->window(), finger_.get()).move(0, AppWindow::center(below));
    QCOMPARE(preview()->source(), below);
    QTest::touchEvent(app_->window(), finger_.get()).release(0, AppWindow::center(below));
    QVERIFY(!preview()->source());
    QCOMPARE(app_->board(), board); // Choosing with the finger plays nothing.

    const QString expected = after(pathOf(moves[1]));
    QTest::touchEvent(app_->window(), finger_.get()).press(0, AppWindow::center(moves[1]));
    QTest::touchEvent(app_->window(), finger_.get()).release(0, AppWindow::center(moves[1]));
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);
}

void TestCoachView::secondFingerEndsTheChoice()
{
    app_->resize({375, 812});
    showOpera(kGoodMove);
    showLines();
    const QString board = app_->board();
    const QPoint first = AppWindow::center(lineMoves()[0]);
    const QPoint second = AppWindow::center(lineMoves()[1]);
    const auto end = [&] {
        QVERIFY(!preview()->source());
        touch().stationary(0).release(1, second);
        touch().move(0, second);
        QVERIFY(!preview()->source());
        touch().release(0, second);
        QCOMPARE(app_->board(), board);
    };
    // While the first one already chooses
    touch().press(0, first);
    QTRY_VERIFY(preview()->source());
    touch().stationary(0).press(1, second);
    end();
    if (QTest::currentTestFailed())
        return; // Another position is on the board now, without these moves.
    // Before that. Both moves wait for a finger that rests, and either can notice it first: Windows does not keep the
    // order of timers that end at almost the same time.
    const int usual = QGuiApplication::styleHints()->mousePressAndHoldInterval();
    const auto restore = qScopeGuard([usual] { QGuiApplication::styleHints()->setMousePressAndHoldInterval(usual); });
    for (const int secondInterval : {usual, usual / 4}) {
        QSignalSpy firstRested(lineMoves()[0], SIGNAL(pressAndHold()));
        QSignalSpy secondRested(lineMoves()[1], SIGNAL(pressAndHold()));
        touch().press(0, first);
        QGuiApplication::styleHints()->setMousePressAndHoldInterval(secondInterval);
        touch().stationary(0).press(1, second);
        QGuiApplication::styleHints()->setMousePressAndHoldInterval(usual);
        // Not a fixed time, because a slow computer may process the end of this wait before the timer of the button.
        QTRY_VERIFY(!firstRested.isEmpty() || !secondRested.isEmpty());
        end();
        if (QTest::currentTestFailed())
            return;
    }
    // The next touch is an ordinary one again.
    const QString expected = after(pathOf(lineMoves()[1]));
    touch().press(0, second);
    touch().release(0, second);
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);
}

void TestCoachView::scrollingShowsNoPreview()
{
    app_->resize({375, 812});
    app_->session()->setGame(core::readPgn("1. e4 (1. d4 d5 2. c4 e6 3. Nc3 Nf6 4. Bg5 Be7 5. e3 O-O 6. Nf3 h6 7. Bh4 b6 8. cxd5 Nxd5 "
                                           "9. Bxe7 Qxe7 10. Nxd5 exd5) e5 2. Nf3 Nc6 1-0").games.front());
    setTab("moves");
    QQuickItem *list = app_->item("MoveList");
    QQuickItem *move = allIn(app_->item("VariationRow"), "MoveButton").at(2);
    const double before = list->property("contentY").toDouble();
    const QPoint start = AppWindow::center(move);
    QSignalSpy changes(preview(), &MovePreview::sourceChanged);
    QTest::touchEvent(app_->window(), finger_.get()).press(0, start);
    for (int step = 1; step <= 6; ++step) {
        QTest::touchEvent(app_->window(), finger_.get()).move(0, start - QPoint(0, 10 * step));
    }
    QVERIFY(list->property("contentY").toDouble() > before + 20);
    QTest::touchEvent(app_->window(), finger_.get()).release(0, start - QPoint(0, 60));
    draw();
    QTest::qWait(350); // Qt believes that the mouse stays where the finger was.
    QCOMPARE(changes.size(), 0);
    QVERIFY(app_->session()->atStart());
}

void TestCoachView::previewByKeyboard()
{
    showOpera(kGoodMove);
    showLines();
    QQuickItem *line = app_->item("EngineLine");
    const int node = app_->session()->currentNode();
    line->forceActiveFocus(Qt::TabFocusReason);
    QCOMPARE(previewed(), after({node, analysis()->position().lines[0].moves, 1}));
    press(Qt::Key_Right);
    press(Qt::Key_Right);
    press(Qt::Key_Left);
    const MovePath second{node, analysis()->position().lines[0].moves, 2};
    QCOMPARE(previewed(), after(second));
    QCOMPARE(app_->session()->currentNode(), node); // The arrow keys do not step through the game meanwhile.
    // Leads beyond what fits into one row
    for (int i = 0; i < 20; ++i)
        press(Qt::Key_Right);
    QVERIFY(line->property("expanded").toBool());
    QCOMPARE(previewed(), after({node, second.moves, static_cast<int>(second.moves.size())}));
    for (int i = 0; i < 20; ++i)
        press(Qt::Key_Left);
    press(Qt::Key_Right);
    const QString expected = after(second);
    press(Qt::Key_Return);
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);

    // The moves in the text of the coach are ordinary stops of the Tab key.
    goToPly(kWeakMove);
    links().at(0)->forceActiveFocus(Qt::TabFocusReason);
    QCOMPARE(preview()->source(), links().at(0));
    press(Qt::Key_Tab);
    QCOMPARE(preview()->source(), links().at(1));
    links().at(1)->setFocus(false);
    QTRY_VERIFY(!preview()->source());
}

void TestCoachView::keyboardStartsAgainInEveryPosition()
{
    showOpera(kGoodMove);
    showLines();
    app_->item("EngineLine")->forceActiveFocus(Qt::TabFocusReason);
    for (int i = 0; i < 3; ++i)
        press(Qt::Key_Right);
    goToPly(kWeakMove); // The lines of this position are already there.
    QVERIFY(app_->item("EngineLine")->property("visualFocus").toBool());
    const QString expected = after({app_->session()->currentNode(), analysis()->position().lines[0].moves, 1});
    press(Qt::Key_Return);
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), expected);
}

void TestCoachView::previewStaysWhileTheLineChanges()
{
    showOpera(kGoodMove);
    showLines();
    QQuickItem *line = app_->item("EngineLine");
    const auto whole = line->property("continuation").value<EvaluationLine>();
    const auto setLength = [&](int length) {
        EvaluationLine part = whole;
        part.names = whole.names.first(length);
        part.moves = whole.moves.first(length);
        part.text = part.names.join(u' ');
        line->setProperty("continuation", QVariant::fromValue(part));
        draw();
    };
    setLength(5);
    const QList<QQuickItem *> moves = lineMoves();
    QVERIFY(moves.size() >= 3);
    QSignalSpy changes(preview(), &MovePreview::sourceChanged);
    const auto changeLength = [&] {
        for (const int length : {6, 4, 8, 3})
            setLength(length);
        QCOMPARE(lineMoves().first(3), moves.first(3));
    };

    moveMouse(AppWindow::center(moves[1]));
    QTRY_COMPARE(preview()->source(), moves[1]);
    changeLength();
    QCOMPARE(changes.size(), 1);
    moveMouse({5, 850});
    QTRY_VERIFY(!preview()->source());

    touch().press(0, AppWindow::center(moves[0]));
    QTRY_COMPARE(preview()->source(), moves[0]);
    changeLength();
    QCOMPARE(preview()->source(), moves[0]);
    touch().move(0, AppWindow::center(moves[2]));
    QCOMPARE(preview()->source(), moves[2]);
    touch().release(0, AppWindow::center(moves[2]));
    QVERIFY(app_->session()->currentNode() == static_cast<int>(opera_.game.mainLine()[kGoodMove]));

    line->forceActiveFocus(Qt::TabFocusReason);
    press(Qt::Key_Right);
    press(Qt::Key_Right);
    QCOMPARE(preview()->source(), moves[2]);
    changeLength();
    QCOMPARE(preview()->source(), moves[2]);
    // The move that the keyboard is on does not exist any more.
    const QString last = after({pathOf(moves[0]).node, whole.moves, 2});
    setLength(2);
    QCOMPARE(preview()->source(), moves[1]);
    press(Qt::Key_Return);
    QCOMPARE(QString::fromStdString(app_->session()->board()->position().fen()), last);
}

// With fewer moves than variations, some rows disappear at the end of the search.
void TestCoachView::linesStayWhenTheSearchEnds()
{
    const core::Game game = core::readPgn("1. e4 e5 1-0").games.front();
    EngineScript script;
    script.add(game, 0, 30, "e2e4 e7e5 g1f3");
    useScript(script);
    app_->session()->setGame(game);
    setTab("lines");
    analysis()->setFollowsBoard(true);
    const QPointer<QQuickItem> line = app_->item("EngineLine");
    QVERIFY(line && !analysis()->position().complete);
    QVERIFY(AppWindow::waitUntil([this] { return analysis()->position().complete; }));
    draw();
    QCOMPARE(analysis()->position().lines.size(), 1);
    QCOMPARE(app_->item("EngineLine"), line);
    QCOMPARE(allIn(app_->item("EngineLines"), "EngineLine").size(), 1);
}

void TestCoachView::previewOfTheMoveList()
{
    app_->load("1. e4 e5 (1... c5 2. Nf3) 2. Nf3 1-0");
    setTab("moves");
    const QList<QQuickItem *> moves = allIn(app_->item("VariationRow"), "MoveButton");
    QCOMPARE(moves.size(), 2);
    moveMouse(AppWindow::center(moves[1]));
    QTRY_COMPARE(preview()->source(), moves[1]);
    QVERIFY(previewed().startsWith("rnbqkbnr/pp1ppppp/8/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R b"));
    // The played moves are right there on the board anyway.
    moveMouse(AppWindow::center(allIn(app_->item("MoveRow"), "MoveButton").at(0)));
    QTRY_VERIFY(!preview()->source());
    // A long click with the mouse is still a click.
    for (QQuickItem *move : {moves[1], allIn(app_->item("MoveRow"), "MoveButton").at(0)}) {
        app_->session()->goToStart();
        moveMouse(AppWindow::center(move));
        QTest::mousePress(app_->window(), Qt::LeftButton, {}, AppWindow::center(move));
        QTRY_VERIFY(move->property("slow").toBool());
        QTest::mouseRelease(app_->window(), Qt::LeftButton, {}, AppWindow::center(move));
        QVERIFY(!app_->session()->atStart());
    }
}

void TestCoachView::previewTurnsWithTheBoard()
{
    showOpera(kWeakMove);
    const auto corner = [this] {
        preview()->show(links().constFirst());
        draw();
        QQuickItem *board = app_->item("PreviewBoard");
        for (QQuickItem *square : allIn(board, "BoardSquare")) {
            if (AppWindow::area(square).contains(AppWindow::area(board).topLeft() + QPointF(8, 8)))
                return square->property("index").toInt();
        }
        return -1;
    };
    QCOMPARE(corner(), 56); // a8
    press(Qt::Key_F);
    QCOMPARE(corner(), 7); // h1
}

void TestCoachView::previewStaysInside()
{
    showOpera(kWeakMove);
    const auto restore = qScopeGuard([this] { app_->appearance()->setTextSize(100); });
    analysis()->setFollowsBoard(true);
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : {QSize(1360, 860), QSize(1024, 768), QSize(480, 640), QSize(375, 812), QSize(360, 640), QSize(812, 375)}) {
            app_->resize(size);
            for (const char *tab : {"coach", "lines"}) {
                const QByteArray where = describe(size, textSize) + ' ' + tab;
                // Where the panel is too small for both, they are shown instead of the board.
                app_->window()->setProperty("wantsOverview", true);
                setTab(tab);
                QList<QQuickItem *> moves = allIn(app_->window()->contentItem(), "MoveLink");
                moves += allIn(app_->item("EngineLines"), "PreviewButton");
                QVERIFY2(!moves.isEmpty(), where);
                for (QQuickItem *move : moves) {
                    preview()->show(move);
                    QCOMPARE(preview()->source(), move);
                    const QRectF board = AppWindow::area(app_->item("PreviewBoard"));
                    QVERIFY2(QRectF(QPointF(0, 0), QSizeF(size)).contains(board), where);
                    QVERIFY2(!board.intersects(AppWindow::area(move->property("contentItem").value<QQuickItem *>())), where);
                    QVERIFY2(board.width() >= 8 * 20, where);
                }
                preview()->close();
            }
        }
    }
}

void TestCoachView::longLinesCanBeExpanded()
{
    showOpera(kGoodMove);
    showLines();
    const qsizetype all = analysis()->position().lines[0].moves.size();
    QVERIFY(lineMoves().size() < all);
    app_->click(app_->itemWithText("Ganze Variante zeigen"));
    draw();
    QCOMPARE(lineMoves().size(), all);
    for (QQuickItem *move : lineMoves())
        QVERIFY(AppWindow::area(app_->item("EngineLine")).contains(AppWindow::area(move)));
    app_->click(app_->itemWithText("Variante kürzen"));
    draw();
    QVERIFY(lineMoves().size() < all);
}

void TestCoachView::newGameEndsThePreview()
{
    showOpera(kGoodMove);
    showLines();
    moveMouse(AppWindow::center(lineMoves()[1]));
    QTRY_VERIFY(preview()->source());
    app_->session()->markSaved();
    app_->session()->setGame(core::readPgn("1. h4 1-0").games.front());
    QVERIFY(!preview()->source());
    draw();
    QVERIFY(!app_->item("PreviewBoard"));

    // While it is about to open
    showOpera(kGoodMove);
    showLines();
    moveMouse({5, 850});
    moveMouse(AppWindow::center(lineMoves()[1]));
    app_->session()->setGame(core::readPgn("1. h4 1-0").games.front());
    QTest::qWait(350);
    QVERIFY(!preview()->source() || pathOf(preview()->source()).leadsThrough(app_->session()->game()));
}

void TestCoachView::lockHidesEverything()
{
    QAccessible::setActive(true);
    const auto accessibleNames = [this] {
        QStringList names;
        QList<QAccessibleInterface *> open{QAccessible::queryAccessibleInterface(app_->window())};
        while (!open.isEmpty()) {
            QAccessibleInterface *item = open.takeFirst();
            if (!item || item->state().invisible)
                continue;
            names << item->text(QAccessible::Name);
            for (int i = 0; i < item->childCount(); ++i)
                open << item->child(i);
        }
        return names.join('\n');
    };
    showOpera(kWeakMove);
    const QString text = coach()->comment().text;
    QVERIFY(accessibleNames().contains(text));
    QVERIFY(accessibleNames().contains("Pfeil: Besser war "));
    showLines();
    moveMouse(AppWindow::center(lineMoves()[1]));
    QTRY_VERIFY(preview()->source());
    // Lines that were played before stay in the list, but have no preview either.
    app_->session()->follow(bestMove()->path());
    QCoreApplication::processEvents();
    goToPly(kWeakMove);
    setTab("moves");
    QQuickItem *variation = allIn(app_->item("VariationRow"), "MoveButton").constFirst();
    preview()->show(variation);
    QCOMPARE(preview()->source(), variation);

    analysis()->setLocked(true);
    QVERIFY(!preview()->source());
    QCOMPARE(bestMove()->kind(), BestMove::None);
    QVERIFY(bestMove()->text().isEmpty() && bestMove()->words().isEmpty());
    QVERIFY(coach()->summaryWords().isEmpty() && coach()->comment().words.isEmpty());
    const QObject *commands = app_->window()->property("menuBar").value<QObject *>()->property("commands").value<QObject *>();
    QVERIFY(!commands->property("keyMove").value<QObject *>()->property("available").toBool());
    for (const QSize size : {QSize(1360, 860), QSize(1024, 768), QSize(375, 812), QSize(360, 640), QSize(812, 375)}) {
        app_->resize(size);
        for (const char *tab : {"coach", "lines", "overview", "moves"}) {
            app_->window()->setProperty("wantsOverview", true);
            setTab(tab);
            press(Qt::Key_B);
            QVERIFY(bestMove()->isShown());
            press(Qt::Key_N);
            QCOMPARE(shownPly(), kWeakMove);
            for (const char *type : {"CoachPanel", "CoachBubble", "CoachText", "CoachButton", "CoachButtons", "BestMoveNote", "BoardArrow", "MoveLink", "EngineLine", "PreviewBoard"})
                QVERIFY2(!app_->item(type), type);
            for (QQuickItem *square : allIn(app_->item("Board"), "BoardSquare"))
                QVERIFY(!square->property("hint").toBool());
        }
        const QString names = accessibleNames();
        for (const char *word : {"Coach", "Besser", "Pfeil", "besten", "Variante", "Bewertung", "Schlüsselzug"})
            QVERIFY2(!names.contains(word), qPrintable(names));
        QVERIFY(!names.contains(text));
    }
    app_->resize({1360, 860});
    for (QQuickItem *move : allIn(app_->item("MoveList"), "MoveButton")) {
        preview()->show(move);
        QVERIFY(!preview()->source());
    }
    QAccessible::setActive(false);
}

void TestCoachView::everythingFits()
{
    // As in tst_layout: a bit wider than one of the widest fonts
    const QFont font = QGuiApplication::font();
    const QFont wide = wideFont();
    showOpera(kWeakMove);
    QGuiApplication::setFont(wide);
    const auto restore = qScopeGuard([&] {
        QGuiApplication::setFont(font);
        app_->appearance()->setTextSize(100);
    });
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : kSizes) {
            goToPly(kWeakMove);
            checkSpace(size, textSize);
            if (QTest::currentTestFailed())
                return;
        }
    }
}

void TestCoachView::checkSpace(const QSize &size, int textSize)
{
    const QByteArray where = describe(size, textSize) + ' ';
    const auto boardSize = [&](const char *tab, bool covers) {
        app_->window()->setProperty("wantsOverview", covers);
        app_->item("AnalysisPage")->setProperty("chosenTab", tab);
        app_->resize(size);
        return app_->item("Board") ? app_->item("Board")->width() : 0;
    };
    // The coach does not take anything from the board.
    const double board = boardSize("moves", false);
    QVERIFY2(board >= 200, where);
    QVERIFY2(boardSize("coach", false) == board, where);
    for (const int ply : textSize == 100 ? QList({0, kWeakMove, kGoodMove}) : QList({kWeakMove})) {
        app_->session()->goTo(static_cast<int>(opera_.game.mainLine()[ply]));
        QCoreApplication::processEvents();
        app_->window()->setProperty("wantsOverview", true); // Another position leads back to the board.
        draw();
        QQuickItem *bubble = app_->item("CoachBubble");
        QVERIFY2(bubble, where);
        // Two lines at least, the rest scrolls.
        QVERIFY2(bubble->height() >= 40, where + QByteArray::number(bubble->height()));
        QQuickItem *bar = app_->item("NavigationBar");
        const double bottom = bar->property("atBottom").toBool() ? AppWindow::area(bar).top() : size.height();
        QVERIFY2(AppWindow::area(bubble).bottom() <= bottom, where);
        if (QQuickItem *controls = app_->item("MoveControls"))
            QVERIFY2(!AppWindow::area(controls).intersects(AppWindow::area(bubble)), where);
        QList<QQuickItem *> open{app_->window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeLast();
            if (!item->isVisible())
                continue;
            open += item->childItems();
            const QString text = textOf(item);
            if (text.isEmpty())
                continue;
            const QByteArray what = where + text.toUtf8();
            const double margin = item->property("fingerMargin").toDouble();
            const QRectF area = AppWindow::area(item).adjusted(margin, margin, -margin, -margin);
            QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1, what);
            const QVariant contentWidth = item->property("contentWidth");
            QVERIFY2(!contentWidth.isValid() || contentWidth.toDouble() <= item->width() + 1,
                     what + ' ' + QByteArray::number(contentWidth.toDouble()) + " > " + QByteArray::number(item->width()));
            QVERIFY2(!item->property("truncated").toBool() || text == analysis()->openingName(), what);
        }
        for (const bool explains : {false, true}) {
            // White made no weak move, so the button for the next one says that.
            singleton<AnalysisSettings>("AnalysisSettings")->setOnlyOwnMistakes(explains);
            draw();
            draw(); // Its text wraps once its width is known.
            checkButtons(where + (explains ? "with a reason" : "with buttons"));
        }
        singleton<AnalysisSettings>("AnalysisSettings")->setOnlyOwnMistakes(false);
    }
}

// Only the text of the coach scrolls. His buttons are completely in view.
void TestCoachView::checkButtons(const QByteArray &where)
{
    QQuickItem *bubble = app_->item("CoachBubble");
    QQuickItem *buttons = app_->item("CoachButtons");
    QVERIFY2(buttons && !bubble->isAncestorOf(buttons), where);
    QVERIFY2(bubble->height() >= 2 * 17, // lines
             where + ' ' + QByteArray::number(bubble->height()));
    const QRectF page = AppWindow::area(app_->item("AnalysisPage"));
    int count = 0;
    for (QQuickItem *button : buttons->childItems()) {
        if (!button->isVisible() || textOf(button).isEmpty())
            continue;
        ++count;
        QVERIFY2(page.contains(AppWindow::area(button)), where);
        QVERIFY2(button->height() >= 44, where);
        QVERIFY2(!AppWindow::area(button).intersects(AppWindow::area(bubble)), where);
        if (QQuickItem *controls = app_->item("MoveControls"))
            QVERIFY2(!AppWindow::area(button).intersects(AppWindow::area(controls)), where);
        const auto *label = button->property("contentItem").value<QQuickItem *>();
        QVERIFY2(label->property("contentHeight").toDouble() <= label->height() + 1, where + ' ' + textOf(button).toUtf8());
        // More would take the space from the text, above all with a font with high lines.
        if (buttons->property("compact").toBool() && app_->appearance()->textSize() == 100)
            QVERIFY2(label->property("lineCount").toInt() <= 2, where + ' ' + textOf(button).toUtf8());
        QVERIFY2(label->property("contentWidth").toDouble() <= label->width() + 1, where + ' ' + textOf(button).toUtf8());
    }
    QVERIFY2(count == 2, where);
}

int main(int argc, char **argv)
{
    // Otherwise the window delivers moves of a finger only before it draws the next time.
    qputenv("QML_NO_TOUCH_COMPRESSION", "1");
    return runAppTest<TestCoachView>(argc, argv);
}
#include "tst_coach_view.moc"
