// SPDX-License-Identifier: GPL-3.0-or-later
#include "tests/core/same_game.h"
#include "tests/room/room_setup.h"

#include "room/protocol/timing.h"

#include <random>

using namespace room;
using namespace std::chrono_literals;

// Rooms with several games between honest apps, in which everything goes wrong that can: slow and broken connections,
// restarts, sleeping devices, players who leave and join again. Random, but the same on every run. The environment
// variables ROOMS and SEED choose more or others.
class TestRandomRooms : public QObject
{
    Q_OBJECT

private slots:
    void rooms();
};

namespace {

class RandomRoom
{
public:
    explicit RandomRoom(unsigned seed) : m_random(seed), m_room(chooseControl()), m_trouble(below(5) * 4)
    {
        constexpr int delays[] = {1, 300, 5'000};
        m_longestDelay = delays[below(3)];
        m_room.begin();
    }

    // Returns what is wrong, empty if nothing.
    QString play()
    {
        for (int game = 1; game <= 3; ++game) {
            if (const QString problem = playGame(game); !problem.isEmpty())
                return QStringLiteral("game %1: %2").arg(game).arg(problem);
            if (const QString problem = meetAgain(); !problem.isEmpty())
                return QStringLiteral("after game %1: %2").arg(game).arg(problem);
        }
        return {};
    }

    int finished = 0; // games with a result that both know
    int open = 0; // games without a result
    int joinedAgain = 0;

private:
    struct Side
    {
        Player &player;
        QString name;
        bool wasAway = false; // by its own fault
    };

    int below(int limit) { return static_cast<int>(m_random() % static_cast<unsigned>(limit)); }
    milliseconds upTo(milliseconds limit) { return milliseconds(below(static_cast<int>(limit.count()) + 1)); }

    std::optional<TimeControl> chooseControl()
    {
        switch (below(3)) {
        case 0: return std::nullopt;
        case 1: return TimeControl{20s + upTo(200s), upTo(3s)};
        default: return TimeControl{1h, 1s};
        }
    }

    QString playGame(int number)
    {
        for (Side &side : m_sides)
            side.wasAway = false;
        for (int step = 0; isPlaying(m_sides[0]) || isPlaying(m_sides[1]); ++step) {
            if (step == 20'000)
                return QStringLiteral("never ends");
            for (Side &side : m_sides) {
                m_room.time.advance(upTo(milliseconds(m_longestDelay / 3)));
                side.player.delay = upTo(milliseconds(m_longestDelay));
                side.player.line->setDelay(upTo(milliseconds(m_longestDelay)));
                if (below(100) < m_trouble)
                    makeTrouble(side);
                act(side);
                if (const QString problem = checkLock(side); !problem.isEmpty())
                    return problem;
            }
            m_room.time.advance(upTo(below(4) ? 800ms : 9s));
        }
        m_room.time.advance(kAbsenceLimit + 1min);
        return checkEnd(number);
    }

    static QString problemOf(const Side &side)
    {
        const std::optional<RoomProblem> problem = side.player.participant->problem();
        return QStringLiteral("problem ") + (problem ? QString::number(static_cast<int>(*problem)) : "none");
    }

    static QString describe(const PlayerChecks &checks)
    {
        return QStringLiteral("suspicion against an honest player: missing %1, invalid %2, game %3, clock %4, "
                              "unlocked %5, background %6")
            .arg(checks.missing).arg(checks.invalidAnswers).arg(checks.differentGame).arg(checks.differentClock)
            .arg(checks.analysisUnlocked).arg(checks.timesInBackground);
    }

    static bool isPlaying(const Side &side) { return side.player.participant->isPlaying(); }

    void makeTrouble(Side &side)
    {
        Player &player = side.player;
        switch (below(8)) {
        case 0:
            player.line->cut();
            break;
        case 1:
            for (const Side &each : m_sides)
                each.player.line->cut();
            break;
        case 2:
            player.line->freeze();
            m_room.time.advance(upTo(25s));
            player.line->thaw();
            break;
        case 3:
            if (isPlaying(side))
                player.start();
            break;
        case 4:
            side.wasAway = true;
            player.reachesHost = false;
            player.line->cut();
            m_room.time.advance(upTo(below(6) ? 20s : 6min));
            player.reachesHost = true;
            break;
        case 5:
            m_room.hostSleeps(upTo(below(4) ? 30s : 7min));
            break;
        case 6:
            m_sides[1].wasAway = true;
            m_room.guestDevice.fallAsleep();
            m_room.black.line->freeze();
            m_room.time.advance(upTo(below(4) ? 30s : 7min));
            m_room.guestDevice.wakeUp();
            m_room.black.line->thaw();
            break;
        default:
            if (below(8) == 0) {
                side.wasAway = true;
                player.participant->leave();
            }
        }
    }

    void act(Side &side)
    {
        Participant &participant = *side.player.participant;
        if (!isPlaying(side) || !participant.game())
            return;
        const std::vector<core::Move> moves = lastPosition(side.player.game()).legalMoves();
        if (!moves.empty())
            participant.move(moves[static_cast<std::size_t>(below(static_cast<int>(moves.size())))]);
        if (below(500) == 0)
            participant.resign();
        if (below(50) == 0)
            participant.agreeToDraw();
        if (below(50) == 0)
            participant.declineDraw();
        if (below(10) == 0)
            participant.claimDraw();
    }

    // Without the lock, there must be no way back into a running game.
    static QString checkLock(const Side &side)
    {
        const Participant &participant = *side.player.participant;
        const bool hasEnded = participant.game() && participant.game()->end();
        const bool mayGoOn = !participant.access().token.isEmpty() && !hasEnded;
        return mayGoOn && !participant.isPlaying() ? side.name + ": unlocked during a game" : QString();
    }

    QString checkEnd(int number)
    {
        for (int i = 0; i < 2; ++i) {
            const Side &side = m_sides[i];
            const Participant &participant = *side.player.participant;
            if (participant.isPlaying())
                return side.name + ": locked for ever";
            if (participant.problem() && participant.problem() != RoomProblem::HostUnreachable)
                return side.name + ": " + problemOf(side);
            // Started again and left before the host has told anything
            if (!participant.game() && participant.state() == Participant::State::Closed)
                continue;
            if (!participant.game() || participant.game()->number() != number)
                return side.name + ": other game, " + problemOf(side) ;
            const std::optional<GameEnd> &end = participant.game()->end();
            if (participant.state() == Participant::State::Joined && !end)
                return side.name + ": does not know the end";
            const Side &other = m_sides[1 - i];
            if (end && end->reason == EndReason::Abandoned && end->loser == otherColor(side.player.color())
                && !other.wasAway)
                return other.name + ": lost without being away";
            if (const std::optional<FairPlayReport> &report = participant.fairPlayReport()) {
                for (const PlayerChecks &checks : report->players) {
                    if (hasHints(checks))
                        return describe(checks);
                }
            } else if (end && participant.state() == Participant::State::Joined) {
                return side.name + ": no report";
            }
        }
        const Player &white = m_room.white;
        const Player &black = m_room.black;
        const bool bothKnow = white.participant->game() && black.participant->game() && white.end() && black.end();
        ++(bothKnow && white.game().result() != core::Result::Open ? finished : open);
        if (!bothKnow)
            return {};
        if (white.end() != black.end())
            return QStringLiteral("different ends");
        if (const QString difference = differenceBetween(white.game(), black.game()); !difference.isEmpty())
            return QStringLiteral("different ") + difference;
        if (white.participant->clock() != black.participant->clock())
            return QStringLiteral("different clocks");
        if (white.participant->fairPlayReport() != black.participant->fairPlayReport())
            return QStringLiteral("different reports");
        return {};
    }

    // Whoever has left or closed the app joins with the invitation, and both begin the next game.
    QString meetAgain()
    {
        for (Side &side : m_sides) {
            if (side.player.state() != Participant::State::Closed && below(3))
                continue;
            ++joinedAgain;
            side.name += QLatin1Char('+');
            // The seat is only free once the host has noticed that the old connection is gone.
            for (int attempt = 0; attempt < 3; ++attempt) {
                side.player.join(side.name);
                m_room.time.advance(kDeadLimit / 2);
                if (side.player.participant->problem() != RoomProblem::RoomFull)
                    break;
            }
        }
        for (const Side &side : m_sides) {
            if (side.player.state() != Participant::State::Joined)
                return side.name + ": cannot join, " + problemOf(side);
            side.player.participant->agreeToRematch();
        }
        m_room.time.advance(kDeadLimit / 2);
        for (const Side &side : m_sides) {
            if (!isPlaying(side))
                return side.name + ": no rematch";
            const std::string_view header = side.player.color() == core::Color::White ? "White" : "Black";
            if (QString::fromStdString(std::string(side.player.game().header(header))) != side.name)
                return side.name + ": wrong name";
        }
        return {};
    }

    std::mt19937 m_random;
    TestRoom m_room;
    int m_trouble; // in 100 moves
    int m_longestDelay = 0;
    std::array<Side, 2> m_sides{Side{m_room.white, "Anna"}, Side{m_room.black, "Ben"}};
};

} // namespace

void TestRandomRooms::rooms()
{
    bool isChosen = false;
    const int chosen = qEnvironmentVariableIntValue("ROOMS", &isChosen);
    const int rooms = isChosen ? chosen : 60;
    const unsigned seed = static_cast<unsigned>(qEnvironmentVariableIntValue("SEED"));
    int finished = 0;
    int open = 0;
    int joinedAgain = 0;
    QStringList problems;
    for (int number = 0; number < rooms; ++number) {
        RandomRoom room(seed + static_cast<unsigned>(number));
        if (const QString problem = room.play(); !problem.isEmpty())
            problems += QStringLiteral("room %1, %2").arg(seed + static_cast<unsigned>(number)).arg(problem);
        finished += room.finished;
        open += room.open;
        joinedAgain += room.joinedAgain;
    }
    qInfo("%d rooms: %d games with a result, %d without, %d times joined again", rooms, finished, open, joinedAgain);
    QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1 problems:\n").arg(problems.size())
                                            + problems.first(std::min<qsizetype>(problems.size(), 15)).join('\n')));
    QVERIFY(finished > rooms / 2);
    QVERIFY(joinedAgain > rooms / 2);
}

QTEST_GUILESS_MAIN(TestRandomRooms)
#include "tst_random_rooms.moc"
