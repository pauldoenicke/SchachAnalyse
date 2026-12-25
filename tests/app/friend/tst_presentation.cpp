// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/pgn_reader.h"
#include "friend_window.h"
#include "presentation/presentation.h"
#include "presentation/shared_board.h"

#include <QFontMetricsF>
#include <QScopeGuard>

using namespace std::chrono_literals;

namespace {

const char *kOpera = R"([Event "Paris"]
[White "Morphy"]
[Black "Duke Karl / Count Isouard"]
[Date "1858.??.??"]
[Result "1-0"]

1. e4 e5 2. Nf3 d6 3. d4 Bg4 4. dxe5 Bxf3 5. Qxf3 dxe5 6. Bc4 Nf6 7. Qb3 Qe7 8. Nc3 c6 9. Bg5 b5 10. Nxb5 cxb5
11. Bxb5+ Nbd7 12. O-O-O Rd8 13. Rxd7 Rxd7 14. Rd1 Qe6 15. Bxd7+ Nxd7 16. Qb8+ Nxb8 17. Rd8# 1-0
)";

core::Game gameOf(const char *pgn)
{
    return core::readPgn(pgn).games.front();
}

// Wider than most fonts, see tst_friend_view
QFont wideFont()
{
    QFont wide = QGuiApplication::font();
    wide.setPixelSize(100);
    wide.setStretch(qRound(100 * 540 / QFontMetricsF(wide).horizontalAdvance(QStringLiteral("Aussehen"))));
    return wide;
}

QList<QQuickItem *> visibleItems(QQuickItem *root)
{
    QList<QQuickItem *> found;
    QList<QQuickItem *> open{root};
    while (!open.isEmpty()) {
        QQuickItem *item = open.takeLast();
        if (!item->isVisible())
            continue;
        found << item;
        open += item->childItems();
    }
    return found;
}

// Whether the item is on a part of the bar that scrolls
bool scrolls(QQuickItem *item, QQuickItem *bar)
{
    for (; item && item != bar; item = item->parentItem()) {
        if (item->inherits("QQuickFlickable"))
            return true;
    }
    return false;
}

} // namespace

// Two apps look at a finished game together: after a game against each other, or with a game that one of them has
// loaded. Rules T3, T4, T5, T6 and H7.
class TestPresentation : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        QSettings().clear();
        friends_ = std::make_unique<TwoFriends>();
    }
    void cleanup()
    {
        const QStringList errors = friends_->errors();
        friends_.reset();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
    }

    void notDuringTheGame();
    void afterTheGame();
    void drawingsFollow();
    void handOverAndTakeOver();
    void lookingAround();
    void endsForBoth();
    void analysisComesFromTheStarter();
    void leaderInTheBackground();
    void connectionInterrupted();
    void connectionLost();
    void presentsALoadedGame();
    void onlyFinishedGames_data();
    void onlyFinishedGames();
    void neverDuringAGameAgainstAFriend();
    void loadingAnotherGameEnds();
    void barFitsEverywhere_data();
    void barFitsEverywhere();

private:
    FriendWindow &anna() { return *friends_->anna; }
    FriendWindow &ben() { return *friends_->ben; }
    Presentation *presentation(FriendWindow &app) { return app.singleton<Presentation>("Presentation"); }
    void pass(room::milliseconds duration = {}) { friends_->pass(duration); }
    // Where the board is, as a presentation shares it
    static std::optional<SharedPlace> place(FriendWindow &app)
    {
        return sharedPlace(app.session()->game(), app.session()->currentNode());
    }
    static bool samePlace(FriendWindow &a, FriendWindow &b)
    {
        const std::optional<SharedPlace> first = place(a);
        const std::optional<SharedPlace> second = place(b);
        return first && second && first->ply == second->ply && first->line == second->line;
    }
    // Fool's mate, Ben wins.
    void finishGame()
    {
        friends_->begin();
        friends_->play({{"f2", "f3"}, {"e7", "e5"}, {"g2", "g4"}, {"d8", "h4"}});
        QCOMPARE(anna().game()->state(), FriendGame::Over);
        QCOMPARE(ben().game()->state(), FriendGame::Over);
    }
    // Anna presents the game that has just ended.
    void present()
    {
        finishGame();
        QVERIFY(anna().shows("Gemeinsam analysieren"));
        anna().press("Gemeinsam analysieren");
        pass();
        QCOMPARE(presentation(anna())->role(), Presentation::Leading);
        QCOMPARE(presentation(ben())->role(), Presentation::Following);
    }
    // Anna presents a loaded game in a room of its own.
    void presentLoaded(const char *pgn = kOpera)
    {
        anna().session()->setGame(gameOf(pgn));
        anna().window()->setProperty("view", "analysis");
        anna().game()->setName(QStringLiteral("Anna"));
        anna().key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(anna().view(), QStringLiteral("friend"));
        anna().press("Einladung erstellen");
        pass();
        QCOMPARE(anna().game()->state(), FriendGame::Inviting);
        friends_->invite();
        QCOMPARE(ben().game()->state(), FriendGame::Invited);
    }
    // Ben with an app that has no engine, so whatever he knows about the game comes from Anna
    void withEngineOnlyForAnna()
    {
        friends_.reset();
        friends_ = std::make_unique<TwoFriends>(engineProgram(QStringLiteral(TEST_ENGINE)));
        friends_->ben.reset();
        friends_->ben = FriendWindow::create(friends_->bensFolder, friends_->rooms.ways());
        QVERIFY(friends_->ben->open());
    }

    std::unique_ptr<TwoFriends> friends_;
};

// T5: as long as the game runs, there is no way into a presentation, neither in the app nor from the other one.
void TestPresentation::notDuringTheGame()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    for (FriendWindow *app : {&anna(), &ben()}) {
        QVERIFY(!presentation(*app)->canStart());
        QVERIFY(!app->shows("Gemeinsam analysieren"));
        QVERIFY(!app->game()->presentProblem().isEmpty());
        app->key(Qt::Key_T, Qt::ControlModifier | Qt::ShiftModifier);
        app->key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        presentation(*app)->start();
        app->game()->participant()->startPresentation(); // as a changed app would
        pass();
    }
    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(presentation(*app)->role(), Presentation::None);
        QVERIFY(app->analysis()->isLocked());
        QVERIFY(!app->session()->isSteered());
        QCOMPARE(app->game()->state(), FriendGame::Playing);
    }
    friends_->play({{"e7", "e5"}});
}

void TestPresentation::afterTheGame()
{
    finishGame();
    QVERIFY(anna().shows("Ben ist noch im Raum. Schaut euch das Spiel zusammen an: Eine Person führt, die andere sieht dasselbe Brett."));
    anna().press("Gemeinsam analysieren");
    pass();
    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(app->view(), QStringLiteral("analysis"));
        QVERIFY(!app->analysis()->isLocked());
        QVERIFY(app->item("PresentationBar")->isVisible());
    }
    QVERIFY(anna().shows("Du präsentierst. Ben sieht dein Brett."));
    QVERIFY(ben().shows("Anna präsentiert. Dein Brett folgt automatisch."));
    QVERIFY(!anna().session()->isSteered());
    QVERIFY(ben().session()->isSteered());

    // Anna goes through the game, and Ben's board follows.
    anna().key(Qt::Key_Home);
    pass();
    QCOMPARE(place(ben())->ply, 0);
    anna().key(Qt::Key_Right);
    anna().key(Qt::Key_Right);
    pass();
    QCOMPARE(place(ben())->ply, 2);
    QVERIFY(samePlace(anna(), ben()));
    // Moves tried out, too
    anna().clickMove("d2", "d4");
    pass();
    QCOMPARE(place(anna())->line, std::vector<std::string>{"d2d4"});
    QVERIFY(samePlace(anna(), ben()));

    // Ben cannot go anywhere himself.
    const int shown = ben().session()->currentNode();
    ben().key(Qt::Key_Left);
    ben().key(Qt::Key_Home);
    ben().session()->goTo(0);
    ben().clickMove("e7", "e5");
    QCOMPARE(ben().session()->currentNode(), shown);
    QVERIFY(samePlace(anna(), ben()));
}

void TestPresentation::drawingsFollow()
{
    present();
    anna().drag("e2", "e4", Qt::RightButton);
    anna().click("d4", Qt::RightButton);
    pass();
    QCOMPARE(anna().session()->drawing()->arrows().size(), 1);
    QCOMPARE(ben().session()->drawing()->arrows().size(), 1);
    QCOMPARE(ben().session()->drawing()->squares().size(), 1);
    QCOMPARE(ben().session()->drawing()->arrows().front().to, anna().session()->drawing()->arrows().front().to);
    // Ben's own drawings would not be seen by Anna, so there are none.
    ben().drag("g8", "f6", Qt::RightButton);
    ben().session()->drawing()->toggle(1, 2, 0);
    ben().session()->drawing()->clear();
    QCOMPARE(ben().session()->drawing()->arrows().size(), 1);
    // A move clears them, as always.
    anna().key(Qt::Key_Left);
    pass();
    QVERIFY(ben().session()->drawing()->isEmpty());
}

void TestPresentation::handOverAndTakeOver()
{
    present();
    anna().press("Steuerung übergeben");
    // At once, before the room has answered
    QCOMPARE(presentation(anna())->role(), Presentation::Following);
    pass();
    QCOMPARE(presentation(ben())->role(), Presentation::Leading);
    QVERIFY(ben().shows("Du präsentierst. Anna sieht dein Brett."));
    QVERIFY(anna().shows("Ben präsentiert. Dein Brett folgt automatisch."));
    ben().key(Qt::Key_Home);
    pass();
    QCOMPARE(place(anna())->ply, 0);

    // Anna takes it back without asking.
    anna().press("Steuerung übernehmen");
    QCOMPARE(presentation(anna())->role(), Presentation::Leading);
    pass();
    QCOMPARE(presentation(ben())->role(), Presentation::Following);
    anna().key(Qt::Key_End);
    pass();
    QCOMPARE(place(ben())->ply, 4);

    // Both at once: one of them leads afterwards, the same in both apps.
    presentation(anna())->handOver();
    presentation(ben())->takeControl();
    pass();
    const std::array roles{presentation(anna())->role(), presentation(ben())->role()};
    QCOMPARE(std::ranges::count(roles, Presentation::Leading), 1);
    QCOMPARE(std::ranges::count(roles, Presentation::Following), 1);
}

void TestPresentation::lookingAround()
{
    present();
    ben().press("Frei umsehen");
    QCOMPARE(presentation(ben())->role(), Presentation::LookingAround);
    QVERIFY(ben().shows("Du siehst dich frei um. Anna präsentiert weiter."));
    QVERIFY(!ben().session()->isSteered());
    ben().key(Qt::Key_Home);
    QCOMPARE(place(ben())->ply, 0);
    anna().key(Qt::Key_Left);
    pass();
    QCOMPARE(place(ben())->ply, 0); // stays
    QCOMPARE(place(anna())->ply, 3);

    ben().press("Wieder folgen");
    pass();
    QCOMPARE(presentation(ben())->role(), Presentation::Following);
    QVERIFY(samePlace(anna(), ben()));
    QVERIFY(ben().session()->isSteered());
}

void TestPresentation::endsForBoth()
{
    present();
    anna().key(Qt::Key_Home);
    anna().clickMove("d2", "d4");
    pass();
    anna().press("Beenden");
    pass();
    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(presentation(*app)->role(), Presentation::None);
        QVERIFY(!app->session()->isSteered());
        QVERIFY(!app->analysis()->isSharedGame());
        QVERIFY(!app->analysis()->isLocked());
    }
    QVERIFY(ben().shows("Anna hat die Präsentation beendet. Deine Analyse bleibt."));
    // Each one goes on alone.
    ben().key(Qt::Key_Home);
    QCOMPARE(place(ben())->ply, 0);
    QCOMPARE(place(anna())->line, std::vector<std::string>{"d2d4"});
    ben().press("Meldung schließen");
    QVERIFY(!ben().item("PresentationBar")); // none in view
    // It can begin again.
    QVERIFY(presentation(ben())->canStart());
}

// Ben's app has no engine at all. Everything that it shows comes from Anna's.
void TestPresentation::analysisComesFromTheStarter()
{
    withEngineOnlyForAnna();
    present();
    QVERIFY(ben().analysis()->isSharedGame());
    QTRY_COMPARE(anna().analysis()->state(), GameAnalysis::Finished);
    pass();
    QTRY_COMPARE(ben().analysis()->evaluatedCount(), ben().analysis()->positionCount());
    QCOMPARE(ben().analysis()->state(), GameAnalysis::Finished);
    QCOMPARE(ben().analysis()->whiteAccuracy(), anna().analysis()->whiteAccuracy());
    QCOMPARE(ben().analysis()->blackAccuracy(), anna().analysis()->blackAccuracy());
    QVERIFY(ben().analysis()->whiteAccuracy() >= 0);
    for (int row = 0; row < anna().analysis()->moves()->rowCount(); ++row) {
        const QModelIndex a = anna().analysis()->moves()->index(row);
        const QModelIndex b = ben().analysis()->moves()->index(row);
        for (const int role : anna().analysis()->moves()->roleNames().keys())
            QCOMPARE(b.data(role), a.data(role));
    }
    anna().key(Qt::Key_Home);
    pass();
    QVERIFY(ben().analysis()->position().valid);
    QVERIFY(!ben().analysis()->position().lines.isEmpty());
    QCOMPARE(ben().analysis()->position().lines.size(), anna().analysis()->position().lines.size());
    QCOMPARE(ben().analysis()->position().scoreText, anna().analysis()->position().scoreText);
    // The evaluation of the board comes from the leader, also for moves tried out.
    anna().clickMove("d2", "d4");
    pass();
    QCOMPARE(place(ben())->line, std::vector<std::string>{"d2d4"});
    QTRY_VERIFY(anna().analysis()->position().valid);
    pass();
    QTRY_VERIFY(ben().analysis()->position().valid);
    QCOMPARE(ben().analysis()->position().node, ben().session()->currentNode());
    QCOMPARE(ben().analysis()->position().scoreText, anna().analysis()->position().scoreText);
    // Afterwards Ben keeps what he has.
    anna().press("Beenden");
    pass();
    QCOMPARE(ben().analysis()->state(), GameAnalysis::Finished);
    QCOMPARE(ben().analysis()->whiteAccuracy(), anna().analysis()->whiteAccuracy());
}

// H7: on a phone in the background, the analysis pauses. The other app says why nothing happens.
void TestPresentation::leaderInTheBackground()
{
    present();
    presentation(anna())->setInBackground(true);
    pass();
    QVERIFY(ben().shows("Anna hat die App verlassen. Die Analyse wartet, bis Anna zurück ist."));
    presentation(anna())->setInBackground(false);
    pass();
    QVERIFY(!ben().shows("Anna hat die App verlassen. Die Analyse wartet, bis Anna zurück ist."));
    QCOMPARE(presentation(ben())->role(), Presentation::Following);
}

// T3: without the connection, Ben's board is his own again. The presentation goes on when it is back.
void TestPresentation::connectionInterrupted()
{
    present();
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(1s);
    QVERIFY(ben().shows("Die Verbindung zu Anna ist unterbrochen. Du kannst dich frei umsehen, bis sie wieder steht."));
    QVERIFY(!ben().session()->isSteered());
    ben().key(Qt::Key_Home);
    QCOMPARE(place(ben())->ply, 0);
    QVERIFY(!ben().analysis()->isLocked());
    anna().key(Qt::Key_Left);

    friends_->rooms.reachable = true;
    pass(10s);
    pass();
    QCOMPARE(presentation(ben())->role(), Presentation::Following);
    QVERIFY(ben().shows("Anna präsentiert. Dein Brett folgt automatisch."));
    QVERIFY(ben().session()->isSteered());
    QVERIFY(samePlace(anna(), ben()));
}

void TestPresentation::connectionLost()
{
    present();
    friends_->rooms.reachable = false;
    friends_->rooms.cut();
    pass(6min);
    pass(1min);
    QCOMPARE(presentation(ben())->role(), Presentation::None);
    QVERIFY(ben().shows("Die Verbindung zu Anna ist abgebrochen, deshalb ist die Präsentation zu Ende. Deine Analyse bleibt."));
    QVERIFY(!ben().session()->isSteered());
    QVERIFY(!ben().analysis()->isSharedGame());
    QVERIFY(!ben().analysis()->isLocked());
    ben().key(Qt::Key_Home);
    QCOMPARE(place(ben())->ply, 0);
}

// The game comes from a file, and Ben gets it from Anna.
void TestPresentation::presentsALoadedGame()
{
    withEngineOnlyForAnna();
    presentLoaded();
    QVERIFY(ben().shows("Präsentation gefunden"));
    QVERIFY(ben().shows("Morphy – Duke Karl / Count Isouard"));
    QVERIFY(ben().shows("1-0 · 1858"));
    QVERIFY(!ben().shows("Bedenkzeit"));
    ben().game()->join();
    pass();
    pass();
    QCOMPARE(presentation(anna())->role(), Presentation::Leading);
    QCOMPARE(presentation(ben())->role(), Presentation::Following);
    QCOMPARE(ben().view(), QStringLiteral("analysis"));
    // No game, no clock, no lock
    for (FriendWindow *app : {&anna(), &ben()}) {
        QVERIFY(!app->game()->isPlaying());
        QVERIFY(!app->analysis()->isLocked());
    }
    const core::Game &game = ben().session()->game();
    QCOMPARE(game.mainLine().size(), anna().session()->game().mainLine().size());
    QCOMPARE(game.result(), core::Result::WhiteWins);
    QCOMPARE(QString::fromUtf8(game.header("White")), QStringLiteral("Morphy"));
    QVERIFY(ben().session()->isModified());
    QVERIFY(ben().session()->fileName().isEmpty());

    anna().key(Qt::Key_End);
    pass();
    QCOMPARE(place(ben())->ply, 33);
    QTRY_COMPARE(anna().analysis()->state(), GameAnalysis::Finished);
    pass();
    QTRY_COMPARE(ben().analysis()->evaluatedCount(), ben().analysis()->positionCount());
    QCOMPARE(ben().analysis()->whiteAccuracy(), anna().analysis()->whiteAccuracy());

    // Ben ends it. Both leave the room, and Ben keeps the game, which is saved nowhere.
    ben().press("Beenden");
    pass();
    pass();
    for (FriendWindow *app : {&anna(), &ben()}) {
        QCOMPARE(presentation(*app)->role(), Presentation::None);
        QCOMPARE(app->game()->state(), FriendGame::Lobby);
    }
    QCOMPARE(ben().session()->game().mainLine().size(), anna().session()->game().mainLine().size());
    QVERIFY(ben().session()->isModified());
    QVERIFY(anna().shows("Ben hat die Präsentation beendet. Deine Analyse bleibt."));
}

void TestPresentation::onlyFinishedGames_data()
{
    QTest::addColumn<QString>("pgn");
    QTest::newRow("open") << QStringLiteral("[White \"Anna\"]\n\n1. e4 e5 *\n");
    QTest::newRow("position") << QStringLiteral("[FEN \"4k3/8/8/8/8/8/4P3/4K3 w - - 0 1\"]\n[SetUp \"1\"]\n\n*\n");
}

// T6: open games and plain positions only get the evaluation.
void TestPresentation::onlyFinishedGames()
{
    QFETCH(QString, pgn);
    anna().session()->setGame(gameOf(pgn.toUtf8().constData()));
    anna().window()->setProperty("view", "analysis");
    anna().game()->setName(QStringLiteral("Anna"));
    QVERIFY(!anna().game()->presentProblem().isEmpty());
    QVERIFY(!anna().shows("Präsentieren …"));
    anna().key(Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(anna().view(), QStringLiteral("analysis"));
    anna().game()->present();
    pass();
    QCOMPARE(anna().game()->state(), FriendGame::Lobby);
    QVERIFY(anna().game()->problem().contains("beendete Partie"));
}

// T5: a presentation never opens the lock of a running game, also not one that somebody else offers.
void TestPresentation::neverDuringAGameAgainstAFriend()
{
    friends_->begin();
    friends_->play({{"e2", "e4"}});
    anna().game()->present();
    QCOMPARE(anna().game()->problem(),
             QStringLiteral("Während einer Partie gegen einen Freund kannst du nicht präsentieren. Nach ihrem Ende geht es wieder."));

    // Clara invites Ben into a presentation.
    DataFolder clarasFolder;
    std::unique_ptr<FriendWindow> clara = FriendWindow::create(clarasFolder, friends_->rooms.ways());
    QVERIFY(clara->open());
    clara->session()->setGame(gameOf(kOpera));
    clara->game()->setName(QStringLiteral("Clara"));
    clara->game()->present();
    pass();
    QCOMPARE(clara->game()->state(), FriendGame::Inviting);
    ben().game()->enter(clara->game()->outgoing());
    pass();
    ben().game()->join();
    pass();
    QCOMPARE(ben().game()->state(), FriendGame::Playing);
    QVERIFY(ben().analysis()->isLocked());
    QCOMPARE(presentation(ben())->role(), Presentation::None);
    QCOMPARE(ben().session()->game().mainLine().size(), 2u);
    friends_->play({{"e7", "e5"}});
    QVERIFY(clara->errors().isEmpty());
}

// A game that Anna loads takes the place of the presented one, so the presentation ends.
void TestPresentation::loadingAnotherGameEnds()
{
    presentLoaded();
    ben().game()->join();
    pass();
    pass();
    QCOMPARE(presentation(anna())->role(), Presentation::Leading);
    anna().session()->setGame(gameOf("1. d4 d5 1-0\n"));
    pass();
    pass();
    QCOMPARE(presentation(anna())->role(), Presentation::None);
    QCOMPARE(presentation(ben())->role(), Presentation::None);
    QVERIFY(!ben().session()->isSteered());
    QCOMPARE(ben().session()->game().mainLine().size(), 34u);
}

void TestPresentation::barFitsEverywhere_data()
{
    QTest::addColumn<QString>("role");
    for (const char *role : {"leading", "following", "looking around", "paused", "ended"})
        QTest::newRow(role) << QString::fromLatin1(role);
}

// L6, H1, H2: the bar fits next to the board and below it, with wide letters and twice the size, without cutting
// anything off.
void TestPresentation::barFitsEverywhere()
{
    QFETCH(QString, role);
    const QFont font = QGuiApplication::font();
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    present();
    FriendWindow &app = role == "leading" ? anna() : ben();
    if (role == "looking around")
        ben().press("Frei umsehen");
    if (role == "paused")
        presentation(anna())->setInBackground(true);
    if (role == "ended")
        anna().press("Beenden");
    pass();
    for (const bool wide : {false, true}) {
        QGuiApplication::setFont(wide ? wideFont() : font);
        for (const int textSize : {100, 200}) {
            app.appearance()->setTextSize(textSize);
            for (const QSize size : {QSize(1360, 860), QSize(1024, 768), QSize(768, 1024), QSize(375, 812), QSize(360, 800),
                                     QSize(800, 360)}) {
                app.resize(size);
                app.window()->grabWindow();
                QQuickItem *bar = app.item("PresentationBar");
                const QByteArray where = QStringLiteral("%1x%2, %3 %%4").arg(size.width()).arg(size.height()).arg(textSize)
                                             .arg(wide ? ", wide" : "").toUtf8();
                QVERIFY2(bar && bar->isVisible() && bar->height() > 0, where);
                const QRectF barArea = AppWindow::area(bar);
                QVERIFY2(barArea.left() >= -1 && barArea.right() <= size.width() + 1 && barArea.top() >= -1
                             && barArea.bottom() <= size.height() + 1, where);
                // T4: who leads is always in view.
                if (role != "ended")
                    QVERIFY2(app.itemWithText(presentation(app)->status()), where);
                for (QQuickItem *item : visibleItems(bar)) {
                    const QString text = item->property("text").toString();
                    if (text.isEmpty() || item->opacity() == 0)
                        continue;
                    const QByteArray what = where + ": " + text.left(40).toUtf8();
                    const QRectF area = AppWindow::area(item);
                    // Below the status, the rest may scroll.
                    QVERIFY2(area.left() >= barArea.left() - 1 && area.right() <= barArea.right() + 1, what);
                    if (!scrolls(item, bar))
                        QVERIFY2(barArea.adjusted(-1, -1, 1, 1).contains(area), what);
                    const QVariant contentWidth = item->property("contentWidth");
                    if (contentWidth.isValid() && item->inherits("QQuickText"))
                        QVERIFY2(contentWidth.toDouble() <= item->width() + 1, what);
                    if (item->inherits("QQuickText"))
                        QVERIFY2(item->property("contentHeight").toDouble() <= item->height() + 1, what);
                }
            }
        }
    }
}

int main(int argc, char **argv)
{
    return runAppTest<TestPresentation>(argc, argv);
}
#include "tst_presentation.moc"
