// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/uci.h"
#include "game/game_session.h"

#include <QRandomGenerator>
#include <QTest>

#include <algorithm>
#include <set>

namespace {

// A session together with a second bookkeeping about which games may still not disappear. Every game has a number.
class CheckedSession
{
public:
    enum Step { Move, Save, LoadGame, BeginFriendGame, EndFriendGame, Rematch, ResumeFriendGame, LeaveWithoutQuestion,
                OpenInAnalysis, LeaveRoom, Close, CloseElsewhere, Discard, SaveAndGoOn, Cancel, kSteps };

    CheckedSession()
    {
        QObject::connect(&session, &GameSession::settled, [this](GameSession::Intention intention) {
            if (intention == GameSession::LeaveRoom) {
                session.endLive();
                givenUp_.erase(onBoard()); // The player had already left, then it stays.
            }
            if (intention != GameSession::Quit)
                forgetGivenUp();
        });
        session.setGame(numbered(core::Game()));
    }

    // Returns false if this step makes no sense right now.
    bool take(Step step)
    {
        before_ = onBoard();
        const bool asks = session.isAsking();
        switch (step) {
        case Move: {
            if (asks || session.isLive())
                return false;
            // One that is not there yet, so it is always a change.
            const core::Game &game = session.game();
            for (const char *move : {"a2a3", "b2b3", "c2c3", "d2d3", "e2e3", "f2f3", "g2g3"}) {
                const auto isIt = [&](core::Game::NodeId id) { return game.node(id).move == core::readUci(game.node(core::Game::kStart).position, move); };
                if (std::ranges::any_of(game.node(core::Game::kStart).children, isIt))
                    continue;
                session.follow({static_cast<int>(core::Game::kStart), {QString::fromLatin1(move)}, 1});
                unsaved.insert(before_);
                return true;
            }
            return false;
        }
        case Save:
            if (asks)
                return false;
            save();
            return true;
        case LoadGame:
            givenUp_.clear();
            session.setGame(numbered(core::Game()));
            if (!session.isAsking())
                forgetGivenUp();
            return true;
        case BeginFriendGame:
        case ResumeFriendGame:
            givenUp_.clear();
            session.stay();
            if (step == BeginFriendGame && session.isLive())
                return false; // That would be a rematch.
            if (step == ResumeFriendGame)
                session.endLive();
            session.beginLive([](const core::Move &) { });
            session.showLive(numbered(core::Game()), core::Color::White);
            return true;
        case EndFriendGame: {
            if (asks || !session.isLive())
                return false;
            core::Game game = session.game();
            game.play(game.node(game.mainLine().back()).position.legalMoves().front());
            game.setResult(core::Result::WhiteWins);
            session.showLive(game, std::nullopt);
            unsaved.insert(before_);
            return true;
        }
        case Rematch: {
            // The only way to lose a game without a question. It is about the one that was live before any question.
            givenUp_.clear();
            session.stay();
            if (!session.isLive())
                return false;
            unsaved.erase(onBoard());
            session.beginLive([](const core::Move &) { });
            session.showLive(numbered(core::Game()), core::Color::White);
            return true;
        }
        case LeaveWithoutQuestion:
            session.endLive();
            return true;
        case OpenInAnalysis:
        case LeaveRoom:
            givenUp_.clear();
            session.stay();
            before_ = onBoard();
            if (!session.isLive())
                return false;
            session.intend(step == LeaveRoom ? GameSession::LeaveRoom : GameSession::Analyze);
            return true;
        case Close:
        case CloseElsewhere:
            if (asks && session.isQuitting())
                return false;
            givenUp_.clear();
            if (step == CloseElsewhere) {
                session.stay();
                before_ = onBoard();
                if (!session.isLive())
                    return false;
            }
            closes = session.mayQuit(step == CloseElsewhere);
            if (step == CloseElsewhere)
                givenUp_.insert(before_);
            return true;
        case Discard:
            if (!asks)
                return false;
            givenUp_.insert(before_);
            settle();
            return true;
        case SaveAndGoOn:
            if (!asks)
                return false;
            save();
            settle();
            return true;
        case Cancel:
            if (!asks)
                return false;
            givenUp_.clear();
            session.stay();
            return true;
        case kSteps:
            break;
        }
        return false;
    }

    // Closes the app at last. Returns the games that it asks about.
    std::set<int> askedAtTheEnd()
    {
        std::set<int> asked;
        session.stay();
        while (!session.mayQuit()) {
            if (!asked.insert(onBoard()).second)
                return {-1}; // The same one again
            session.settle();
        }
        return asked;
    }

    // Games that nobody has decided about when the window closes
    std::set<int> lostByClosing() const
    {
        std::set<int> lost = unsaved;
        for (const int game : givenUp_)
            lost.erase(game);
        return lost;
    }

    int onBoard() const
    {
        const std::string_view number = session.game().header("Event");
        return number.empty() ? 0 : std::stoi(std::string(number));
    }

    GameSession session;
    std::set<int> unsaved;
    bool closes = false; // Nothing is left to ask, so the window is gone.

private:
    core::Game numbered(core::Game game)
    {
        game.setHeader("Event", std::to_string(++last_));
        return game;
    }
    void save()
    {
        session.markSavedTo({QUrl(QStringLiteral("file:///a.pgn")), {}, {}});
        unsaved.erase(before_);
    }
    void settle()
    {
        session.settle();
        if (session.isQuitting() && !session.isAsking())
            closes = true;
    }
    // What the user wanted has happened, so these games are really gone.
    void forgetGivenUp()
    {
        for (const int game : std::exchange(givenUp_, {}))
            unsaved.erase(game);
    }

    int last_ = 0;
    int before_ = 0;
    std::set<int> givenUp_; // for the current intention
};

} // namespace

// Whatever the user does in whatever order: a game that is not saved only disappears if the user has given it up, and
// what the user has cancelled does not count.
class TestUnsavedGames : public QObject
{
    Q_OBJECT

private slots:
    void everyShortOrder();
    void manyLongOrders();
    void runningGameStays();
    void closingAgainKeepsTheQuestion();
    void takenOverGameIsNotAskedAbout();
    void movingAfterTheDecisionAsksAgain();
    void cancellingPutsTheGameBackFirst();

private:
    static void check(const std::vector<int> &steps)
    {
        CheckedSession checked;
        QStringList names;
        for (const int step : steps) {
            if (!checked.take(static_cast<CheckedSession::Step>(step)))
                return; // Another order covers it without this step.
            names << QString::number(step);
            if (checked.closes)
                break;
        }
        const std::set<int> asked = checked.closes ? std::set<int>() : checked.askedAtTheEnd();
        const std::set<int> unsaved = checked.closes ? checked.lostByClosing() : checked.unsaved;
        if (asked == unsaved)
            return;
        const auto list = [](const std::set<int> &games) {
            QStringList numbers;
            for (const int game : games)
                numbers << QString::number(game);
            return numbers.join(u',');
        };
        QFAIL(qPrintable("Steps " + names.join(u' ') + ": unsaved " + list(unsaved) + ", asked about " + list(asked)));
    }
};

void TestUnsavedGames::everyShortOrder()
{
    constexpr int kLength = 5;
    std::vector<int> steps(kLength, 0);
    while (true) {
        check(steps);
        if (QTest::currentTestFailed())
            return;
        int index = 0;
        while (index < kLength && ++steps[index] == CheckedSession::kSteps)
            steps[index++] = 0;
        if (index == kLength)
            return;
    }
}

void TestUnsavedGames::manyLongOrders()
{
    QRandomGenerator random(1); // always the same ones
    for (int i = 0; i < 20'000; ++i) {
        CheckedSession checked;
        std::vector<int> steps;
        while (steps.size() < 14) {
            const int step = random.bounded(CheckedSession::kSteps);
            if (step == CheckedSession::Rematch && random.bounded(4) > 0)
                continue;
            if (checked.take(static_cast<CheckedSession::Step>(step)))
                steps.push_back(step);
            if (checked.closes)
                break;
        }
        check(steps);
        if (QTest::currentTestFailed())
            return;
    }
}

void TestUnsavedGames::runningGameStays()
{
    CheckedSession checked;
    GameSession &session = checked.session;
    QVERIFY(checked.take(CheckedSession::Move));
    QVERIFY(checked.take(CheckedSession::BeginFriendGame));
    session.setLocked(true);
    const int running = checked.onBoard();
    session.setGame(core::Game());
    QCOMPARE(checked.onBoard(), running);
    // It is taken over elsewhere, and there is a question about the moves below it.
    QVERIFY(!session.mayQuit(true));
    QVERIFY(checked.onBoard() != running);
    session.setGame(core::Game());
    QVERIFY(session.isAsking() && session.isQuitting());
    session.stay();
    QCOMPARE(checked.onBoard(), running);
    QVERIFY(session.isLive() && session.coversMoves());
}

void TestUnsavedGames::closingAgainKeepsTheQuestion()
{
    CheckedSession checked;
    GameSession &session = checked.session;
    checked.take(CheckedSession::Move);
    checked.take(CheckedSession::BeginFriendGame);
    checked.take(CheckedSession::EndFriendGame);
    QVERIFY(!session.mayQuit());
    session.settle();
    const int second = checked.onBoard();
    // The first decision still counts, the second one is still missing.
    QVERIFY(!session.mayQuit());
    QCOMPARE(checked.onBoard(), second);
    session.settle();
    QVERIFY(session.mayQuit());
    QVERIFY(!session.isAsking());
}

void TestUnsavedGames::takenOverGameIsNotAskedAbout()
{
    CheckedSession checked;
    GameSession &session = checked.session;
    checked.take(CheckedSession::BeginFriendGame);
    checked.take(CheckedSession::EndFriendGame);
    QVERIFY(session.mayQuit(true));
    session.stay();
    QVERIFY(!session.mayQuit(false));
}

// The window needs a moment to say goodbye to the friend.
void TestUnsavedGames::movingAfterTheDecisionAsksAgain()
{
    CheckedSession checked;
    GameSession &session = checked.session;
    checked.take(CheckedSession::Move);
    QVERIFY(!session.mayQuit());
    session.settle();
    QVERIFY(session.mayQuit());
    session.follow({0, {"h2h3"}, 1});
    QVERIFY(!session.mayQuit());
}

// Whoever hears that the question is over sees the game from before again, not the one below that was asked about.
void TestUnsavedGames::cancellingPutsTheGameBackFirst()
{
    CheckedSession checked;
    GameSession &session = checked.session;
    QVERIFY(checked.take(CheckedSession::Move));
    QVERIFY(checked.take(CheckedSession::BeginFriendGame));
    QVERIFY(checked.take(CheckedSession::EndFriendGame));
    QVERIFY(checked.take(CheckedSession::Save));
    const int shown = checked.onBoard();
    session.setGame(core::Game());
    QVERIFY(session.isAsking());
    QVERIFY(checked.onBoard() != shown); // The one below is asked about.
    std::vector<int> seen;
    const auto note = [&] { seen.push_back(checked.onBoard()); };
    QObject::connect(&session, &GameSession::asksChanged, note);
    QObject::connect(&session, &GameSession::replacementPendingChanged, note);
    QObject::connect(&session, &GameSession::replacementCancelled, note);
    session.stay();
    QCOMPARE(seen, (std::vector<int>{shown, shown, shown}));
}

QTEST_GUILESS_MAIN(TestUnsavedGames)
#include "tst_unsaved_games.moc"
