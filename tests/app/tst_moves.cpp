// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

class TestMoves : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(app_.open()); }
    void init() { app_.startOver(); }
    void cleanupTestCase() { QVERIFY2(app_.errors().isEmpty(), qPrintable(app_.errors().join('\n'))); }

    void rowsWithVariationsAndComments();
    void blackBegins();
    void navigationWithButtons();
    void clickOnMoveShowsPosition();
    void currentMoveStaysVisible();
    void currentMoveStaysVisibleInLongVariations();
    void triedMovesBecomeVariations();
    void deepNestingIsNoProblem();
    void playersAndClocks();
    void capturedPieces();

private:
    QVariant value(int row, MoveListModel::Role role)
    {
        const MoveListModel *moves = app_.session()->moves();
        return moves->data(moves->index(row), role);
    }
    QStringList parts(int row)
    {
        QStringList texts;
        for (const VariationPart &part : value(row, MoveListModel::PartsRole).value<QList<VariationPart>>())
            texts << part.text;
        return texts;
    }

    AppWindow app_;
};

void TestMoves::rowsWithVariationsAndComments()
{
    app_.loader()->loadText("1. e4 {[%eval 0.3] Zentrum} e5 2. Nf3 Nc6 (2... d6 3. d4 (3. Bc4 Be7) 3... exd4) 3. Bb5! 1-0");
    QStringList rows;
    for (int row = 0; row < app_.session()->moves()->rowCount(); ++row) {
        switch (value(row, MoveListModel::KindRole).toInt()) {
        case MoveListModel::Moves:
            rows << value(row, MoveListModel::NumberRole).toString() + '|' + value(row, MoveListModel::WhiteTextRole).toString()
                    + '|' + value(row, MoveListModel::BlackTextRole).toString();
            break;
        case MoveListModel::Variation:
            rows << value(row, MoveListModel::DepthRole).toString() + ": " + parts(row).join(' ');
            break;
        default: rows << value(row, MoveListModel::TextRole).toString();
        }
    }
    QCOMPARE(rows, QStringList({"1|e4|", "Zentrum", "1||e5", "2|Sf3|Sc6", "1: 2… d6 3. d4", "2: 3. Lc4 Le7", "1: 3… exd4",
                                "3|Lb5!|", "1-0, Weiß gewinnt"}));
}

void TestMoves::blackBegins()
{
    app_.loader()->loadText("4k3/8/8/8/8/8/8/4K2R b K - 0 12");
    app_.drag("e8", "d7");
    app_.drag("e1", "g1");
    QCOMPARE(value(0, MoveListModel::NumberRole).toInt(), 12);
    QCOMPARE(value(0, MoveListModel::BlackTextRole).toString(), "Kd7");
    QCOMPARE(value(1, MoveListModel::WhiteTextRole).toString(), "O-O");
}

void TestMoves::navigationWithButtons()
{
    app_.loader()->loadExample();
    app_.window()->grabWindow();
    QVERIFY(!app_.itemWithText("Zum Anfang")); // disabled at the start
    app_.click(app_.itemWithText("Zug vor"));
    app_.click(app_.itemWithText("Zug vor"));
    QCOMPARE(app_.session()->currentNode(), 2);
    app_.click(app_.itemWithText("Zug zurück"));
    QCOMPARE(app_.session()->currentNode(), 1);
    app_.click(app_.itemWithText("Zum Ende"));
    QCOMPARE(app_.board(), "1n1Rkb1r/p4ppp/4q3/4p1B1/4P3/8/PPP2PPP/2K5");
    app_.click(app_.itemWithText("Zum Anfang"));
    QVERIFY(app_.session()->atStart());
}

void TestMoves::clickOnMoveShowsPosition()
{
    app_.loader()->loadText("1. e4 e5 (1... c5 2. Nf3) 2. d4 *");
    app_.window()->grabWindow();
    app_.click(app_.itemWithText("1… c5"));
    QCOMPARE(app_.board(), "rnbqkbnr/pp1ppppp/8/2p5/4P3/8/PPPP1PPP/RNBQKBNR");
    app_.click(app_.itemWithText("d4"));
    QCOMPARE(app_.board(), "rnbqkbnr/pppp1ppp/8/4p3/3PP3/8/PPP2PPP/RNBQKBNR");
}

void TestMoves::currentMoveStaysVisible()
{
    app_.resize({375, 812});
    app_.loader()->loadExample();
    const auto isVisible = [this](const QString &move) {
        app_.window()->grabWindow();
        QQuickItem *button = app_.itemWithText(move);
        return button && AppWindow::area(app_.item("MoveList")).contains(AppWindow::area(button));
    };
    app_.session()->goToEnd();
    QTRY_VERIFY(isVisible("Td8#"));
    app_.session()->goTo(1);
    QTRY_VERIFY(isVisible("e4"));
    app_.resize({1360, 860});
}

void TestMoves::currentMoveStaysVisibleInLongVariations()
{
    QString variation;
    const QStringList moves{"Nf3", "Nf6", "Ng1", "Ng8"};
    for (int i = 0; i < 160; ++i)
        variation += (i % 2 ? QString() : QString::number(i / 2 + 1) + ". ") + moves.at(i % 4) + ' ';
    app_.loader()->loadText("1. e4 (" + variation + ") e5 *");
    for (const QSize size : {QSize(1360, 860), QSize(375, 812)}) {
        app_.resize(size);
        for (const int node : {161, 80, 3, 120}) {
            app_.session()->goTo(node);
            const auto current = [this]() -> QQuickItem * {
                app_.window()->grabWindow();
                return app_.current(app_.item("MoveList"));
            };
            QTRY_VERIFY(current());
            QTRY_VERIFY2(AppWindow::area(app_.item("MoveList")).contains(AppWindow::area(current())), qPrintable(QString::number(node)));
        }
    }
    app_.resize({1360, 860});
}

void TestMoves::triedMovesBecomeVariations()
{
    app_.loader()->loadText("1. e4 e5 2. Nf3 *");
    app_.session()->goTo(1);
    app_.drag("c7", "c5");
    QCOMPARE(parts(1), QStringList("1… c5"));
    // The same move again does not add anything.
    app_.session()->goTo(1);
    app_.drag("c7", "c5");
    QCOMPARE(app_.session()->game().node(1).children.size(), 2);
    app_.session()->goTo(1);
    app_.drag("e7", "e5");
    QCOMPARE(app_.session()->currentNode(), 2);
    // The played moves stay the same.
    QCOMPARE(app_.session()->game().mainLine().size(), 4);
}

void TestMoves::deepNestingIsNoProblem()
{
    QString pgn = "1. e4 ";
    for (int i = 0; i < 2000; ++i)
        pgn += i % 2 ? "(1. d4 " : "(1. e4 ";
    app_.loader()->loadText(pgn + QString(")").repeated(2000) + " *");
    QVERIFY(app_.loader()->error().isEmpty());
    QVERIFY(!app_.window()->grabWindow().isNull());
}

void TestMoves::playersAndClocks()
{
    app_.loader()->loadText("[White \"Anna\"]\n[WhiteElo \"1850\"]\n[Black \"?\"]\n[Result \"*\"]\n\n"
                            "1. e4 {[%clk 1:05:09]} e5 {[%clk 0:08:59]} 2. d4 {[%clk 0:00:07]} *");
    QCOMPARE(app_.session()->white().name, "Anna");
    QCOMPARE(app_.session()->white().rating, "1850");
    QCOMPARE(app_.session()->white().clock, "");
    QCOMPARE(app_.session()->black().name, "Schwarz");
    app_.session()->goTo(2);
    QCOMPARE(app_.session()->white().clock, "1:05:09");
    QCOMPARE(app_.session()->black().clock, "8:59");
    app_.session()->goTo(3);
    QCOMPARE(app_.session()->white().clock, "0:07");
}

void TestMoves::capturedPieces()
{
    // En passant, then a capture by the queen
    app_.loader()->loadText("1. e4 a6 2. e5 d5 3. exd6 Qxd6 4. Nf3 Qxd2+ *");
    app_.session()->goTo(5);
    QCOMPARE(app_.session()->white().captured, QStringList("bP"));
    QCOMPARE(app_.session()->white().advantage, 1);
    app_.session()->goToEnd();
    QCOMPARE(app_.session()->black().captured, QStringList({"wP", "wP"}));
    QCOMPARE(app_.session()->black().advantage, 1);
    QCOMPARE(app_.session()->white().advantage, 0);
    QCOMPARE(app_.session()->black().capturedText, "Weißer Bauer, Weißer Bauer");
}

int main(int argc, char **argv)
{
    return runAppTest<TestMoves>(argc, argv);
}
#include "tst_moves.moc"
