// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend_window.h"

#include "load/game_saver.h"

#include <QStyleHints>

#include <set>

using namespace std::chrono_literals;

// Every question about unsaved games, combined with every answer and with closing the window, whatever is at stake. The
// same without a window, but in every order, is in tst_unsaved_games.
class TestFriendQuestions : public QObject
{
    Q_OBJECT

private slots:
    // Only tst_friend_saving is about double clicks.
    void initTestCase() { QGuiApplication::styleHints()->setMouseDoubleClickInterval(20); }
    void nothingDisappears_data();
    void nothingDisappears();

private:
    // A game that is on the board. The others have different first moves.
    static QString nameOf(FriendWindow &app)
    {
        const core::Game &game = app.session()->game();
        const QString first = game.mainLine().size() < 2 ? QString() : QString::number(game.node(game.mainLine()[1]).move->to.index);
        return first == QString::number(core::Square::at(4, 3).index) ? "friend" : first == QString::number(core::Square::at(3, 3).index) ? "own" : "loaded";
    }
    void check(const QString &state, const QString &intention, const QString &answer, bool &wasAsked);
};

void TestFriendQuestions::nothingDisappears_data()
{
    QTest::addColumn<QString>("state");
    QTest::addColumn<QString>("intention");
    for (const char *state : {"both unsaved", "game kept", "only the game", "room gone", "in the analysis"}) {
        for (const char *intention : {"load", "analyze", "leave", "quit", "invitation"}) {
            // Without the room, only these are different.
            if (state != QByteArray("room gone") || intention == QByteArray("quit") || intention == QByteArray("leave"))
                QTest::addRow("%s, %s", state, intention) << state << intention;
        }
    }
}

void TestFriendQuestions::nothingDisappears()
{
    QFETCH(QString, state);
    QFETCH(QString, intention);
    for (const char *answer : {"none", "cancel", "discard", "save"}) {
        bool wasAsked = false;
        check(state, intention, answer, wasAsked);
        if (QTest::currentTestFailed() || !wasAsked)
            return; // Without a question, there are no other answers.
    }
}

void TestFriendQuestions::check(const QString &state, const QString &intention, const QString &answer, bool &wasAsked)
{
    QSettings().clear();
    TwoFriends friends;
    FriendWindow &ben = *friends.ben;
    const QTemporaryDir folder;
    const QByteArray where = (state + ", " + intention + ", " + answer).toUtf8();
    std::set<QString> unsaved;

    QSettings().setValue("friend/keepsGames", state == "game kept");
    if (state != "only the game") {
        ben.load("1. d4 d5 *");
        ben.session()->goToEnd();
        ben.drag("c2", "c4");
        unsaved.insert("own");
    }
    friends.begin();
    friends.play({{"e2", "e4"}, {"e7", "e5"}});
    ben.game()->resign();
    friends.pass();
    if (state != "game kept")
        unsaved.insert("friend");
    if (state == "room gone" || intention == "invitation") {
        friends.anna->game()->leave();
        friends.pass();
        QTRY_VERIFY(!friends.anna->game()->isClosing());
    }
    if (state == "in the analysis") {
        ben.press("Partie analysieren");
        QTRY_VERIFY(ben.shows("Verwerfen"));
        ben.press("Verwerfen");
        unsaved.erase("own");
        QTRY_VERIFY(!ben.session()->isAsking());
    }

    std::set<QString> givenUp; // since the user has begun with something
    const auto answerWith = [&](const QString &answer) {
        QTRY_VERIFY2(ben.shows("Verwerfen"), where);
        const QString asked = nameOf(ben);
        QVERIFY2(unsaved.contains(asked) && !givenUp.contains(asked), where + " asks about " + asked.toUtf8());
        QVERIFY2(ben.shows(asked == "friend" ? "Deine Partie gegen einen Freund ist noch nicht gespeichert und geht sonst verloren."
                                             : "Deine ausprobierten Züge sind noch nicht gespeichert und gehen sonst verloren."), where);
        if (answer == "discard") {
            givenUp.insert(asked);
            ben.press("Verwerfen");
        } else if (answer == "cancel") {
            givenUp.clear();
            ben.press("Abbrechen");
        } else if (answer == "save") {
            // Like the dialog for files
            QCOMPARE(ben.singleton<GameSaver>("GameSaver")->save(QUrl::fromLocalFile(folder.filePath(asked + ".pgn"))), "");
            unsaved.erase(asked);
            QMetaObject::invokeMethod(ben.item("FileDialogs"), "saved", QString());
        }
    };

    if (intention == "load") {
        ben.load("1. c4 *");
    } else if (intention == "analyze") {
        ben.window()->setProperty("view", "friend");
        ben.press("Partie analysieren");
    } else if (intention == "leave") {
        ben.window()->setProperty("view", "friend");
        ben.press("Raum verlassen");
    } else if (intention == "quit") {
        ben.window()->close();
    } else if (intention == "invitation") {
        friends.createRoom();
        ben.game()->enter(friends.anna->game()->outgoing());
        friends.pass();
    }
    wasAsked = ben.session()->isAsking();
    if (answer != "none") {
        for (int i = 0; i < 2 && ben.session()->isAsking(); ++i) {
            answerWith(answer);
            if (QTest::currentTestFailed())
                return;
        }
    }
    // The user has got what he wanted, so these are gone for good.
    if (answer == "discard" && !ben.session()->isAsking()) {
        for (const QString &game : std::exchange(givenUp, {}))
            unsaved.erase(game);
    } else if (!ben.session()->isQuitting()) {
        givenUp.clear();
    }

    // Closing the window at any of these moments still asks about everything that is left.
    if (ben.window()->isVisible())
        ben.window()->close();
    for (int i = 0; i < 3; ++i) {
        QTRY_VERIFY2(ben.session()->isAsking() || !ben.window()->isVisible(), where);
        if (!ben.window()->isVisible())
            break;
        answerWith("discard");
        if (QTest::currentTestFailed())
            return;
    }
    QVERIFY2(!ben.window()->isVisible(), where);
    for (const QString &game : givenUp)
        unsaved.erase(game);
    QVERIFY2(unsaved.empty(), where + ": not asked about " + (unsaved.empty() ? QByteArray() : unsaved.begin()->toUtf8()));
    QCOMPARE(friends.errors(), QStringList());
}

int main(int argc, char **argv)
{
    return runAppTest<TestFriendQuestions>(argc, argv);
}
#include "tst_friend_questions.moc"
