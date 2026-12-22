// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"

#include "load/game_saver.h"

class TestUnsaved : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { app_ = std::make_unique<AppWindow>(); QVERIFY(app_->open()); }
    void init() { app_->startOver(); }
    void cleanupTestCase()
    {
        QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n')));
        app_.reset();
    }

    void nothingToLoseMeansNoQuestion();
    void newGameAsks_data();
    void newGameAsks();
    void loadingAsks();
    void damagedTextDoesNotAsk();
    void cancelledChoiceStaysOpen();
    void savingClearsTheQuestion();
    void otherShortcutsAreBlocked();
    void quittingAsks();
    void quittingWithoutMovesCloses();

private:
    bool asks() { return app_->itemWithText("Verwerfen") != nullptr; }
    void press(const char *text) { app_->click(app_->itemWithText(text)); }

    std::unique_ptr<AppWindow> app_;
};

void TestUnsaved::nothingToLoseMeansNoQuestion()
{
    app_->loader()->loadExample();
    app_->session()->goToEnd();
    app_->session()->goTo(0);
    app_->drag("e2", "e4"); // exists already
    QVERIFY(!app_->session()->isModified());
    QTest::keyClick(app_->window(), Qt::Key_N, Qt::ControlModifier);
    QVERIFY(!asks());
    QCOMPARE(app_->session()->moves()->rowCount(), 0);
}

void TestUnsaved::newGameAsks_data()
{
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<int>("moves");
    QTest::newRow("discard") << QByteArray("Verwerfen") << 0;
    QTest::newRow("cancel") << QByteArray("Abbrechen") << 1;
    QTest::newRow("escape") << QByteArray() << 1;
}

void TestUnsaved::newGameAsks()
{
    QFETCH(QByteArray, answer);
    QFETCH(int, moves);
    app_->drag("e2", "e4");
    QTest::keyClick(app_->window(), Qt::Key_N, Qt::ControlModifier);
    QTRY_VERIFY(asks());
    QCOMPARE(app_->session()->currentNode(), 1);
    QTRY_VERIFY(app_->itemWithText("Speichern")->hasActiveFocus());
    if (answer.isEmpty())
        QTest::keyClick(app_->window(), Qt::Key_Escape);
    else
        press(answer);
    QTRY_VERIFY(!asks());
    QCOMPARE(app_->session()->moves()->rowCount(), moves);
    QVERIFY(!app_->session()->isReplacementPending());
}

void TestUnsaved::loadingAsks()
{
    app_->drag("e2", "e4");
    app_->loader()->loadText("1. d4 (1. e5) d5 *");
    QTRY_VERIFY(asks());
    press("Verwerfen");
    QTRY_VERIFY(!asks());
    QCOMPARE(app_->session()->game().mainLine().size(), 3);
    // The hints belong to the new game and appear together with it.
    QVERIFY(app_->loader()->notice().contains("e5"));
}

void TestUnsaved::damagedTextDoesNotAsk()
{
    app_->drag("e2", "e4");
    app_->loader()->loadText("1. e5");
    QVERIFY(!asks());
    QVERIFY(!app_->loader()->error().isEmpty());
}

void TestUnsaved::cancelledChoiceStaysOpen()
{
    app_->drag("e2", "e4");
    app_->loader()->loadText("1. d4 *\n\n1. c4 *");
    QVERIFY(!asks()); // only the choice replaces the game
    app_->loader()->choose(1);
    QTRY_VERIFY(asks());
    press("Abbrechen");
    QTRY_VERIFY(!asks());
    QCOMPARE(app_->loader()->choices()->count(), 2);
    QCOMPARE(app_->session()->currentNode(), 1);
    app_->loader()->dismissChoices();
}

void TestUnsaved::savingClearsTheQuestion()
{
    const QTemporaryDir folder;
    app_->drag("e2", "e4");
    QVERIFY(app_->session()->isModified());
    QCOMPARE(app_->singleton<GameSaver>("GameSaver")->save(QUrl::fromLocalFile(folder.filePath("a.pgn"))), "");
    QVERIFY(!app_->session()->isModified());
    app_->session()->newGame();
    QVERIFY(!asks());

    // Saving from the question continues with the new game, a failure keeps the moves.
    QObject *dialogs = app_->item("FileDialogs");
    QVERIFY(dialogs);
    app_->drag("e2", "e4");
    app_->session()->newGame();
    QTRY_VERIFY(asks());
    QMetaObject::invokeMethod(dialogs, "saved", QString("Fehler"));
    QTRY_VERIFY(!asks());
    QCOMPARE(app_->session()->currentNode(), 1);
    app_->session()->newGame();
    QTRY_VERIFY(asks());
    QMetaObject::invokeMethod(dialogs, "saved", QString());
    QTRY_VERIFY(!asks());
    QCOMPARE(app_->session()->moves()->rowCount(), 0);
}

void TestUnsaved::otherShortcutsAreBlocked()
{
    app_->drag("e2", "e4");
    app_->session()->newGame();
    QTRY_VERIFY(asks());
    QTest::keyClick(app_->window(), Qt::Key_Left);
    QTest::keyClick(app_->window(), Qt::Key_L, Qt::ControlModifier);
    QCOMPARE(app_->session()->currentNode(), 1);
    QCOMPARE(app_->window()->property("view").toString(), "analysis");
    press("Abbrechen");
    QTRY_VERIFY(!asks());
}

void TestUnsaved::quittingAsks()
{
    AppWindow app;
    QVERIFY(app.open());
    app.drag("e2", "e4");
    QTest::keyClick(app.window(), Qt::Key_Q, Qt::ControlModifier);
    QTRY_VERIFY(app.itemWithText("Abbrechen"));
    QVERIFY(app.window()->isVisible());
    app.click(app.itemWithText("Abbrechen"));
    QTRY_VERIFY(!app.itemWithText("Abbrechen"));
    app.window()->close();
    QTRY_VERIFY(app.itemWithText("Verwerfen"));
    app.click(app.itemWithText("Verwerfen"));
    QTRY_VERIFY(!app.window()->isVisible());
}

void TestUnsaved::quittingWithoutMovesCloses()
{
    AppWindow app;
    QVERIFY(app.open());
    app.loader()->loadExample();
    app.window()->close();
    QVERIFY(!app.window()->isVisible());
}

int main(int argc, char **argv)
{
    return runAppTest<TestUnsaved>(argc, argv);
}
#include "tst_unsaved.moc"
