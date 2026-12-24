// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include <QPointingDevice>

#include <algorithm>
#include <cstdlib>

namespace {

constexpr char kStart[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR";
constexpr char kAfterE4[] = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR";
constexpr char kPromotion[] = "4k3/P7/8/8/8/8/8/4K3 w - - 0 1";
constexpr char kCastling[] = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";

// Of any color channel in any pixel. The software renderer sometimes rounds a repainted edge differently.
int greatestDifference(const QImage &a, const QImage &b)
{
    int greatest = a.size() == b.size() ? 0 : 255;
    for (int y = 0; y < a.height() && greatest < 255; ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QRgb first = a.pixel(x, y), second = b.pixel(x, y);
            greatest = std::max({greatest, std::abs(qRed(first) - qRed(second)), std::abs(qGreen(first) - qGreen(second)),
                                 std::abs(qBlue(first) - qBlue(second))});
        }
    }
    return greatest;
}

} // namespace

class TestBoard : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(app_.open()); }
    void init() { app_.startOver(); }
    void cleanupTestCase() { QVERIFY2(app_.errors().isEmpty(), qPrintable(app_.errors().join('\n'))); }

    void moveByClick();
    void moveByDrag();
    void moveByTap();
    void moveByTouchDrag();
    void moveByKeyboard();
    void moveOnFlippedBoard();
    void illegalMovesChangeNothing();
    void selectionShowsTargets();
    void castling_data();
    void castling();
    void promotionByClick();
    void promotionByKeyboard();
    void promotionCanBeCancelled();
    void drawingWithRightButton();
    void drawingByTouch();
    void knightArrowIsBent();
    void rightClickOnlyCancelsTheDrag();
    void interruptedDragIsForgotten();
    void checkIsHighlighted();
    void arrowsTurnWithTheBoard();
    void slideEndsInPlace();
    void newPositionEndsTheSlide();
    void squaresHaveNames();

private:
    void touch(const char *from, const char *to)
    {
        QTest::touchEvent(app_.window(), device_).press(0, app_.square(from));
        if (qstrcmp(from, to) != 0) {
            QTest::touchEvent(app_.window(), device_).move(0, (app_.square(from) + app_.square(to)) / 2);
            QTest::touchEvent(app_.window(), device_).move(0, app_.square(to));
        }
        QTest::touchEvent(app_.window(), device_).release(0, app_.square(to));
    }

    // A picture of the window has more pixels than the window if the screen is scaled.
    QColor colorAt(const QImage &picture, const QPoint &point) { return picture.pixelColor(point * app_.window()->devicePixelRatio()); }

    AppWindow app_;
    QPointingDevice *device_ = QTest::createTouchDevice(); // belongs to Qt
};

void TestBoard::moveByClick()
{
    app_.click("e2");
    app_.click("e4");
    QCOMPARE(app_.board(), kAfterE4);
}

void TestBoard::moveByDrag()
{
    app_.drag("e2", "e4");
    QCOMPARE(app_.board(), kAfterE4);
}

void TestBoard::moveByTap()
{
    touch("e2", "e2");
    touch("e4", "e4");
    QCOMPARE(app_.board(), kAfterE4);
}

void TestBoard::moveByTouchDrag()
{
    touch("e2", "e4");
    QCOMPARE(app_.board(), kAfterE4);
}

void TestBoard::moveByKeyboard()
{
    app_.item("Board")->forceActiveFocus(Qt::TabFocusReason);
    // Begins on e2.
    QTest::keyClick(app_.window(), Qt::Key_Return);
    QTest::keyClick(app_.window(), Qt::Key_Up);
    QTest::keyClick(app_.window(), Qt::Key_Up);
    QTest::keyClick(app_.window(), Qt::Key_Return);
    QCOMPARE(app_.board(), kAfterE4);
    // On the board the arrow keys choose squares. Escape gives them back to the moves.
    QTest::keyClick(app_.window(), Qt::Key_Left);
    QCOMPARE(app_.session()->currentNode(), 1);
    QTest::keyClick(app_.window(), Qt::Key_Escape);
    QTest::keyClick(app_.window(), Qt::Key_Left);
    QCOMPARE(app_.session()->currentNode(), 0);
}

void TestBoard::moveOnFlippedBoard()
{
    QTest::keyClick(app_.window(), Qt::Key_F);
    app_.drag("e2", "e4");
    QTest::keyClick(app_.window(), Qt::Key_F);
    QCOMPARE(app_.board(), kAfterE4);
}

void TestBoard::illegalMovesChangeNothing()
{
    app_.click("e2");
    app_.click("e5");
    app_.drag("e2", "d3");
    app_.drag("e7", "e5"); // not the side to move
    app_.drag("g1", "g3");
    QTest::mousePress(app_.window(), Qt::LeftButton, {}, app_.square("e2"));
    QTest::mouseMove(app_.window(), {1, 400});
    QTest::mouseRelease(app_.window(), Qt::LeftButton, {}, {1, 400});
    QCOMPARE(app_.board(), kStart);
    QCOMPARE(app_.session()->moves()->rowCount(), 0);
}

void TestBoard::selectionShowsTargets()
{
    BoardModel *board = app_.session()->board();
    app_.click("g1");
    QCOMPARE(board->selected(), 6);
    QVERIFY(board->isTarget(21) && board->isTarget(23) && !board->isTarget(22));
    app_.click("b1");
    QCOMPARE(board->selected(), 1);
    app_.click("b1");
    QCOMPARE(board->selected(), -1);
}

void TestBoard::castling_data()
{
    QTest::addColumn<QByteArray>("target");
    QTest::addColumn<QString>("expected");
    QTest::newRow("king side") << QByteArray("g1") << "r3k2r/8/8/8/8/8/8/R4RK1";
    QTest::newRow("queen side") << QByteArray("c1") << "r3k2r/8/8/8/8/8/8/2KR3R";
}

void TestBoard::castling()
{
    QFETCH(QByteArray, target);
    QFETCH(QString, expected);
    app_.load(kCastling);
    app_.click("e1");
    app_.click(target);
    QCOMPARE(app_.board(), expected);
}

void TestBoard::promotionByClick()
{
    app_.load(kPromotion);
    app_.drag("a7", "a8");
    QCOMPARE(app_.session()->promotionSquare(), 56);
    QTRY_VERIFY(app_.itemWithText("Springer"));
    app_.click(app_.itemWithText("Springer"));
    QCOMPARE(app_.board(), "N3k3/8/8/8/8/8/8/4K3");
    QCOMPARE(app_.session()->promotionSquare(), -1);
}

void TestBoard::promotionByKeyboard()
{
    app_.load(kPromotion);
    app_.drag("a7", "a8");
    QTRY_VERIFY(app_.itemWithText("Dame") && app_.itemWithText("Dame")->hasActiveFocus());
    QTest::keyClick(app_.window(), Qt::Key_Down);
    QTest::keyClick(app_.window(), Qt::Key_Space);
    QCOMPARE(app_.board(), "R3k3/8/8/8/8/8/8/4K3");
}

void TestBoard::promotionCanBeCancelled()
{
    app_.load(kPromotion);
    app_.drag("a7", "a8");
    QTRY_VERIFY(app_.itemWithText("Dame") && app_.itemWithText("Dame")->hasActiveFocus());
    QTest::keyClick(app_.window(), Qt::Key_Escape);
    QTRY_COMPARE(app_.session()->promotionSquare(), -1);
    QCOMPARE(app_.board(), "4k3/P7/8/8/8/8/8/4K3");
    QTRY_VERIFY(!app_.itemWithText("Dame"));
}

void TestBoard::drawingWithRightButton()
{
    BoardDrawing *drawing = app_.session()->drawing();
    app_.click("e4", Qt::RightButton);
    app_.click("d4", Qt::RightButton, Qt::ShiftModifier);
    app_.click("c4", Qt::RightButton, Qt::AltModifier);
    app_.click("b4", Qt::RightButton, Qt::ControlModifier);
    QCOMPARE(drawing->squares().size(), 4);
    for (int color = 0; color < 4; ++color)
        QCOMPARE(drawing->squares().at(color).color, color);
    app_.drag("g1", "f3", Qt::RightButton);
    QCOMPARE(drawing->arrows().size(), 1);
    QCOMPARE(drawing->arrows().constFirst().to, 21);

    app_.click("e4", Qt::RightButton);
    QCOMPARE(drawing->squares().size(), 3);
    QCOMPARE(app_.board(), kStart);
    app_.click("e5");
    QVERIFY(drawing->isEmpty());
}

void TestBoard::drawingByTouch()
{
    BoardDrawing *drawing = app_.session()->drawing();
    QTest::keyClick(app_.window(), Qt::Key_Z);
    app_.window()->grabWindow();
    app_.click(app_.itemWithText("Blau"));
    touch("e2", "e2");
    touch("e2", "e4");
    QCOMPARE(drawing->squares().size(), 1);
    QCOMPARE(drawing->squares().constFirst().color, 2);
    QCOMPARE(drawing->arrows().size(), 1);
    QCOMPARE(app_.board(), kStart);
    app_.click(app_.itemWithText("Alle Markierungen löschen"));
    QVERIFY(drawing->isEmpty());
    QTest::keyClick(app_.window(), Qt::Key_Z);
}

void TestBoard::knightArrowIsBent()
{
    const BoardDrawing *drawing = app_.session()->drawing();
    QCOMPARE(drawing->shape(12, 28, 0).outline().size(), 8);
    const QList<QPointF> knight = drawing->shape(6, 21, 0).outline(); // g1 to f3
    QCOMPARE(knight.size(), 10);
    // Up the g file first, and the tip in the middle of f3
    QVERIFY(QRectF(QPointF(6.3, 5.3), QPointF(6.7, 7.3)).contains(knight.at(1)));
    QVERIFY(knight.contains(QPointF(5.5, 5.5)));
}

void TestBoard::rightClickOnlyCancelsTheDrag()
{
    QTest::mousePress(app_.window(), Qt::LeftButton, {}, app_.square("e2"));
    QTest::mouseMove(app_.window(), app_.square("e3"));
    QTest::mouseMove(app_.window(), app_.square("e4"));
    QTest::mousePress(app_.window(), Qt::RightButton, {}, app_.square("e4"));
    QTest::mouseRelease(app_.window(), Qt::RightButton, {}, app_.square("e4"));
    QTest::mouseRelease(app_.window(), Qt::LeftButton, {}, app_.square("e4"));
    QCOMPARE(app_.board(), kStart);
    QVERIFY(app_.session()->drawing()->isEmpty());
    // The next one works as usual.
    app_.drag("e2", "e4");
    QCOMPARE(app_.board(), kAfterE4);
}

void TestBoard::interruptedDragIsForgotten()
{
    app_.window()->grabWindow();
    app_.click("e2");
    const QImage before = app_.window()->grabWindow();
    QTest::mousePress(app_.window(), Qt::LeftButton, {}, app_.square("e2"));
    QTest::mouseMove(app_.window(), app_.square("e3"));
    QTest::mouseMove(app_.window(), app_.square("e4"));
    QVERIFY(app_.window()->grabWindow() != before);
    // For example a phone call, or another part of the window takes over
    app_.window()->mouseGrabberItem()->ungrabMouse();
    QCOMPARE(app_.window()->grabWindow(), before);
    QTest::mouseRelease(app_.window(), Qt::LeftButton, {}, app_.square("e4"));
    QCOMPARE(app_.board(), kStart);
}

void TestBoard::checkIsHighlighted()
{
    const auto corner = [this](const char *square) {
        const int size = app_.item("Board")->property("squareSize").toInt();
        return colorAt(app_.window()->grabWindow(), app_.square(square) + QPoint(size / 2 - 8, size / 2 - 8));
    };
    app_.load("4k3/8/8/8/8/8/3R4/4K3 w - - 0 1");
    const QColor normal = corner("e8");
    app_.drag("d2", "e2");
    const QColor check = corner("e8");
    QVERIFY(check != normal);
    QVERIFY(check.red() > 150 && check.green() < 80 && check.blue() < 80);
    const BoardModel *board = app_.session()->board();
    QVERIFY(board->data(board->index(60), BoardModel::CheckRole).toBool());
    QVERIFY(!board->data(board->index(4), BoardModel::CheckRole).toBool());
}

void TestBoard::arrowsTurnWithTheBoard()
{
    for (int turn = 0; turn < 2; ++turn) {
        const QImage before = app_.window()->grabWindow();
        app_.drag("a3", "a6", Qt::RightButton);
        const QImage after = app_.window()->grabWindow();
        QVERIFY(colorAt(after, app_.square("a4")) != colorAt(before, app_.square("a4")));
        QVERIFY(colorAt(after, app_.square("a5")) != colorAt(before, app_.square("a5")));
        QCOMPARE(colorAt(after, app_.square("h5")), colorAt(before, app_.square("h5")));
        app_.session()->drawing()->clear();
        QTest::keyClick(app_.window(), Qt::Key_F);
    }
}

void TestBoard::slideEndsInPlace()
{
    // Far more steps than an animation has time for
    app_.loadExample();
    for (int i = 0; i < 33; ++i)
        QTest::keyClick(app_.window(), Qt::Key_Right);
    QTest::qWait(250);
    const QImage animated = app_.window()->grabWindow();
    app_.session()->goToStart();
    app_.session()->goToEnd();
    QVERIFY(greatestDifference(app_.window()->grabWindow(), animated) <= 2);
}

void TestBoard::newPositionEndsTheSlide()
{
    const QImage start = app_.window()->grabWindow();
    app_.click("e2");
    app_.click("e4");
    app_.startOver();
    QCOMPARE(app_.window()->grabWindow(), start);
}

void TestBoard::squaresHaveNames()
{
    const auto name = [this](int square) {
        const BoardModel *board = app_.session()->board();
        return board->data(board->index(square), BoardModel::NameRole).toString();
    };
    QCOMPARE(name(4), "e1, Weißer König");
    QCOMPARE(name(28), "e4");
    app_.click("e2");
    QCOMPARE(name(12), "e2, Weißer Bauer, ausgewählt");
    QCOMPARE(name(28), "e4, möglicher Zug");
}

int main(int argc, char **argv)
{
    return runAppTest<TestBoard>(argc, argv);
}
#include "tst_board.moc"
