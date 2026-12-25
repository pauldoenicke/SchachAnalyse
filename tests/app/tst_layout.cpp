// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include <QFontMetricsF>
#include <QMarginsF>
#include <QQmlContext>
#include <QQmlProperty>
#include <QScopeGuard>

class TestLayout : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(app_.open()); app_.loadExample(); app_.session()->goToEnd(); }
    void cleanupTestCase() { QVERIFY2(app_.errors().isEmpty(), qPrintable(app_.errors().join('\n'))); }

    void arrangement_data();
    void arrangement();
    void everySizeInBetweenWorks();
    void nothingIsTooWide_data();
    void nothingIsTooWide();
    void choicesShowTheirState_data();
    void choicesShowTheirState();
    void largeTextUsesTheNarrowLayout();
    void boardStaysUsable_data();
    void boardStaysUsable();
    void longRatingStaysInside();
    void rotationKeepsTheState();
    void safeAreaAndKeyboard();

private:
    AppWindow app_;
};

namespace {

QFont wideFont()
{
    QFont wide = QGuiApplication::font();
    wide.setPixelSize(100);
    wide.setStretch(qRound(100 * 540 / QFontMetricsF(wide).horizontalAdvance(QStringLiteral("Aussehen"))));
    return wide;
}

} // namespace

void TestLayout::arrangement_data()
{
    enum Navigation { Text, Icons, Bottom };
    QTest::addColumn<QSize>("size");
    QTest::addColumn<int>("navigation");
    QTest::newRow("L1") << QSize(1360, 860) << int(Text);
    QTest::newRow("L1 smallest") << QSize(1121, 768) << int(Text);
    QTest::newRow("L2") << QSize(1024, 768) << int(Icons);
    QTest::newRow("L2 smallest") << QSize(981, 700) << int(Icons);
    QTest::newRow("L3 tablet") << QSize(768, 1024) << int(Bottom);
    QTest::newRow("L3 largest") << QSize(980, 768) << int(Bottom);
    QTest::newRow("L3 phone") << QSize(375, 812) << int(Bottom);
    QTest::newRow("D2 smallest window") << QSize(480, 640) << int(Bottom);
    QTest::newRow("H1 360") << QSize(360, 800) << int(Bottom);
    QTest::newRow("H1 393") << QSize(393, 852) << int(Bottom);
    QTest::newRow("H1 412") << QSize(412, 915) << int(Bottom);
    QTest::newRow("H2 800") << QSize(800, 360) << int(Icons);
    QTest::newRow("H2 852") << QSize(852, 393) << int(Icons);
    QTest::newRow("H2 915") << QSize(915, 412) << int(Icons);
}

void TestLayout::arrangement()
{
    QFETCH(QSize, size);
    QFETCH(int, navigation);
    app_.resize(size);
    QCOMPARE(app_.window()->size(), size);
    const QRectF window(QPointF(0, 0), QSizeF(size));
    QQuickItem *bar = app_.item("NavigationBar");
    const QRectF barArea = AppWindow::area(bar);
    const QRectF board = AppWindow::area(app_.item("Board"));
    const QRectF moves = AppWindow::area(app_.item("MoveList"));

    const bool bottom = navigation == 2;
    QCOMPARE(bar->property("atBottom").toBool(), bottom);
    QCOMPARE(bar->property("iconsOnly").toBool(), navigation == 1);
    if (bottom) {
        QCOMPARE(barArea.bottom(), window.bottom());
        QVERIFY(moves.top() >= board.bottom());
        QVERIFY(moves.bottom() <= barArea.top());
    } else {
        QVERIFY(moves.left() >= board.right());
        QVERIFY(board.left() >= barArea.right());
    }
    // L5: square and completely visible with both players
    QCOMPARE(board.width(), board.height());
    QVERIFY(board.width() >= 8 * 30);
    const QRectF view = AppWindow::area(app_.item("BoardView"));
    QVERIFY(window.contains(view));
    QVERIFY(view.contains(board));
    // H1: the board uses the width of a phone, apart from the margin.
    if (size.width() < 480)
        QVERIFY(board.width() > size.width() - 24);
    // At least one move is always in view.
    QVERIFY(moves.height() >= 44);
}

// D2: dragging the edge of the window
void TestLayout::everySizeInBetweenWorks()
{
    for (const int textSize : {100, 200}) {
        app_.appearance()->setTextSize(textSize);
        for (int width = 480; width <= 1440; width += 32) {
            const QSize size(width, width % 64 == 0 ? 640 : 900);
            app_.resize(size);
            const QByteArray where = QByteArray::number(width) + 'x' + QByteArray::number(size.height()) + ' ' + QByteArray::number(textSize);
            const QRectF window(QPointF(0, 0), QSizeF(size));
            const QRectF board = AppWindow::area(app_.item("Board"));
            QVERIFY2(board.width() >= 200 && board.width() == board.height(), where);
            QVERIFY2(window.contains(AppWindow::area(app_.item("BoardView"))), where);
            QVERIFY2(window.contains(AppWindow::area(app_.item("MoveControls"))), where);
            QVERIFY2(window.contains(AppWindow::area(app_.item("AppMenuBar"))), where);
            QVERIFY2(AppWindow::area(app_.item("AppMenuBar")).bottom() <= AppWindow::area(app_.item("BoardView")).top(), where);
        }
    }
    app_.appearance()->setTextSize(100);
}

void TestLayout::nothingIsTooWide_data()
{
    QTest::addColumn<QString>("view");
    QTest::addColumn<int>("textSize");
    for (const char *view : {"analysis", "load", "friend", "connection", "appearance"}) {
        for (const int textSize : {100, 200})
            QTest::addRow("%s %d", view, textSize) << view << textSize;
    }
}

void TestLayout::nothingIsTooWide()
{
    QFETCH(QString, view);
    QFETCH(int, textSize);
    // Default fonts differ. Stretch the one here to a fixed width, a bit more than DejaVu Sans,
    // which is one of the widest.
    const QFont font = QGuiApplication::font();
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    QGuiApplication::setFont(wideFont());
    app_.appearance()->setTextSize(textSize);
    app_.window()->setProperty("view", view);
    for (const QSize size : {QSize(360, 800), QSize(800, 360), QSize(1024, 768)}) {
        app_.resize(size);
        QList<QQuickItem *> open{app_.window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeLast();
            if (!item->isVisible())
                continue;
            open += item->childItems();
            if (item->property("text").toString().isEmpty())
                continue;
            const QRectF area = AppWindow::area(item);
            QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1,
                     qPrintable(QStringLiteral("%1 at width %2").arg(item->property("text").toString()).arg(size.width())));
            const QVariant contentWidth = item->property("contentWidth");
            if (contentWidth.isValid() && !item->inherits("QQuickTextInput")) // A field scrolls its text.
                QVERIFY2(contentWidth.toDouble() <= item->width() + 1, qPrintable(item->property("text").toString()));
        }
    }
    app_.appearance()->setTextSize(100);
    app_.window()->setProperty("view", "analysis");
}

void TestLayout::choicesShowTheirState_data()
{
    QTest::addColumn<QString>("view");
    QTest::addColumn<int>("textSize");
    for (const char *view : {"friend", "appearance", "analysisSettings", "stockfish"}) {
        for (const int textSize : {100, 200})
            QTest::addRow("%s %d", view, textSize) << view << textSize;
    }
}

// B2: the chosen one has a symbol and not only another color. That must not cost space or cover the text.
void TestLayout::choicesShowTheirState()
{
    QFETCH(QString, view);
    QFETCH(int, textSize);
    const QFont font = QGuiApplication::font();
    const auto restore = qScopeGuard([&] {
        QGuiApplication::setFont(font);
        app_.appearance()->setTextSize(100);
        app_.window()->setProperty("view", "analysis");
    });
    QGuiApplication::setFont(wideFont());
    app_.appearance()->setTextSize(textSize);
    app_.window()->setProperty("view", view);
    for (const QSize size : {QSize(1360, 860), QSize(1024, 768), QSize(768, 1024), QSize(480, 640), QSize(375, 812), QSize(360, 800),
                             QSize(800, 360)}) {
        app_.resize(size);
        int chosen = 0;
        int choices = 0;
        QList<QQuickItem *> open{app_.window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *button = open.takeLast();
            if (!button->isVisible())
                continue;
            open += button->childItems();
            if (!QByteArray(button->metaObject()->className()).startsWith("ChoiceButton"))
                continue;
            ++choices;
            const QByteArray where = QStringLiteral("%1 at width %2").arg(button->property("text").toString()).arg(size.width()).toUtf8();
            const bool isChosen = button->property("chosen").toBool();
            QCOMPARE(QQmlProperty(button, "Accessible.checkable", qmlContext(button)).read().toBool(), true);
            QCOMPARE(QQmlProperty(button, "Accessible.checked", qmlContext(button)).read().toBool(), isChosen);
            QQuickItem *mark = nullptr;
            for (QQuickItem *child : button->childItems()) {
                if (child->isVisible() && child->property("icon").toString().endsWith("/check.svg"))
                    mark = child;
            }
            QVERIFY2((mark != nullptr) == isChosen, where);
            QVERIFY2(button->width() >= 44 && button->height() >= 44, where);
            auto *text = button->property("contentItem").value<QQuickItem *>();
            QVERIFY2(text->property("contentWidth").toDouble() <= text->width() + 1, where);
            QVERIFY2(text->property("contentHeight").toDouble() <= text->height() + 1, where);
            if (!isChosen)
                continue;
            ++chosen;
            const QRectF area = AppWindow::area(mark);
            QVERIFY2(AppWindow::area(button).contains(area), where);
            QVERIFY2(!AppWindow::area(text).intersects(area), where);
        }
        QVERIFY2(chosen >= 1 && choices >= chosen, QByteArray::number(size.width()));
    }
}

void TestLayout::largeTextUsesTheNarrowLayout()
{
    app_.resize({1360, 860});
    app_.appearance()->setTextSize(200);
    app_.window()->grabWindow();
    QVERIFY(app_.item("NavigationBar")->property("atBottom").toBool());
    app_.appearance()->setTextSize(100);
}

void TestLayout::boardStaysUsable_data()
{
    QTest::addColumn<QSize>("size");
    for (const QSize size : {QSize(360, 640), QSize(480, 640), QSize(375, 812), QSize(360, 800), QSize(800, 360), QSize(1024, 768)})
        QTest::addRow("%dx%d", size.width(), size.height()) << size;
}

void TestLayout::boardStaysUsable()
{
    QFETCH(QSize, size);
    for (const int textSize : {100, 150, 200}) {
        for (const char *view : {"analysis", "appearance"}) {
            for (const bool drawing : {false, true}) {
                app_.appearance()->setTextSize(textSize);
                app_.window()->setProperty("view", view);
                app_.resize(size);
                if (drawing)
                    QTest::keyClick(app_.window(), Qt::Key_Z);
                app_.window()->grabWindow();
                const auto cleanUp = qScopeGuard([&] {
                    if (drawing)
                        QTest::keyClick(app_.window(), Qt::Key_Z);
                });
                const QByteArray where = QByteArray(view) + ' ' + QByteArray::number(textSize) + (drawing ? " drawing" : "");
                QQuickItem *board = app_.item("Board");
                const bool analysis = qstrcmp(view, "analysis") == 0;
                QVERIFY2(board || !analysis, where);
                // Squares of at least 25 pixels, or no board at all next to the settings
                if (board)
                    QVERIFY2(board->width() >= 200, where + ": " + QByteArray::number(board->width()));
                if (analysis) {
                    QVERIFY2(app_.item("MoveList")->height() >= 24 || drawing, where + ": " + QByteArray::number(app_.item("MoveList")->height()));
                    const QRectF controls = AppWindow::area(app_.item("MoveControls"));
                    QVERIFY2(QRectF(QPointF(0, 0), QSizeF(size)).contains(controls), where);
                    QVERIFY2(!app_.item("NavigationBar")->property("atBottom").toBool()
                                 || controls.bottom() <= AppWindow::area(app_.item("NavigationBar")).top(), where);
                }
            }
        }
    }
    app_.appearance()->setTextSize(100);
    app_.window()->setProperty("view", "analysis");
}

void TestLayout::longRatingStaysInside()
{
    app_.resize({360, 800});
    const QString rating = QString("9").repeated(300);
    app_.load("[WhiteElo \"" + rating + "\"]\n\n1. e4 d5 2. exd5 *");
    app_.session()->goToEnd();
    app_.window()->grabWindow();
    QVERIFY(AppWindow::area(app_.itemWithText(rating)).right() <= 200);
    app_.loadExample();
    app_.session()->goToEnd();
}

void TestLayout::rotationKeepsTheState()
{
    app_.resize({375, 812});
    app_.window()->setProperty("view", "load");
    app_.session()->goTo(7);
    app_.window()->grabWindow();
    app_.click(app_.itemWithText("Benutzername, Partie-Link, PGN oder FEN"));
    QTest::keyClick(app_.window(), Qt::Key_L, Qt::ControlModifier);
    QTest::keyClick(app_.window(), Qt::Key_A);
    QQuickItem *input = app_.window()->activeFocusItem();
    app_.resize({812, 375});
    QCOMPARE(app_.window()->property("view").toString(), "load");
    QCOMPARE(input->property("text").toString(), "a");
    QCOMPARE(app_.session()->currentNode(), 7);
    app_.window()->setProperty("view", "analysis");
}

void TestLayout::safeAreaAndKeyboard()
{
    app_.resize({375, 812});
    // As on a phone with a camera cutout at the top and a gesture bar at the bottom
    QQmlProperty margins(app_.window(), "SafeArea.additionalMargins", qmlContext(app_.window()));
    QVERIFY(margins.isValid());
    margins.write(QVariant::fromValue(QMarginsF(0, 47, 0, 34)));
    app_.window()->grabWindow();
    QVERIFY(AppWindow::area(app_.item("BoardView")).top() >= 47);
    QCOMPARE(AppWindow::area(app_.item("NavigationBar")).bottom(), 812 - 34);

    app_.window()->setProperty("view", "load");
    app_.window()->setProperty("keyboardHeight", 300);
    app_.window()->grabWindow();
    QVERIFY(AppWindow::area(app_.item("LoadPage")).bottom() <= 812 - 300);
}

int main(int argc, char **argv)
{
    return runAppTest<TestLayout>(argc, argv);
}
#include "tst_layout.moc"
