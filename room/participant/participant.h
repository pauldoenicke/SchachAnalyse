// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/connection/connection.h"
#include "room/fairplay/witness.h"
#include "room/participant/access.h"
#include "room/participant/followed_game.h"
#include "room/participant/room_problem.h"
#include "room/presentation/followed_presentation.h"
#include "room/protocol/message.h"
#include "room/time/time_source.h"

#include <QObject>

#include <memory>
#include <optional>

namespace room {

// One of the two players in a room, on their own side of the connection. Knows the state of the room, sends what the
// player does, and comes back by itself after a lost connection.
//
// isPlaying() decides about the lock of engine, analysis, coach and other games. It stays true while the connection
// is lost, and ends only
// - when the host reports the end of the game, or
// - when this object gives up its seat for good. Then the token is gone and there is no way back into the game, so
//   nobody gains anything by it. See leave(). The app has to make sure that no other window has the token.
// So it also stays true if another app has taken over the seat with the same token.
// The app has to store access() as long as isPlaying() is true, and to delete it afterwards. If it finds one at the
// start, it creates the participant with it again, and isPlaying() is true from the first moment.
class Participant : public QObject
{
    Q_OBJECT

public:
    enum class State {
        Connecting, // for the first time
        Invited, // greeting() tells what kind of room it is. Waits for join().
        Joined,
        Interrupted, // was joined and tries to come back
        Closed, // for good, see problem()
    };
    Q_ENUM(State)

    // Begins to connect at once. time has to live longer than this object.
    Participant(Dial dial, const Access &access, AppStatusReader app, TimeSource &time, QObject *parent = nullptr);

    ~Participant() override;

    State state() const;
    // Set if the state is Closed, but not after leave().
    std::optional<RoomProblem> problem() const { return m_problem; }
    const Access &access() const { return m_access; }
    bool isPlaying() const;

    const std::optional<Greeting> &greeting() const { return m_greeting; }
    // Own seat and players, known from Joined on
    int seat() const { return m_seat; }
    const std::array<std::optional<PlayerState>, 2> &players() const { return m_players; }
    // How long the other player has been away. Empty if nobody is.
    std::optional<milliseconds> opponentAway() const;

    // The running or last game, empty before the first one. It stays available when the state is Closed.
    const FollowedGame *game() const { return m_game ? &*m_game : nullptr; }
    std::optional<ClockTimes> clock() const;
    // Of the last game, shortly after its end. Empty without checks.
    const std::optional<FairPlayReport> &fairPlayReport() const { return m_report; }

    // Only needed once. Whoever calls it before Invited agrees to any kind of room.
    void join(const QString &name);
    // False if the move is not possible. Also works while the connection is interrupted, it is sent later then.
    bool move(const core::Move &move);
    // All of these do nothing unless the state is Joined.
    void resign();
    void agreeToDraw(); // offers a draw or accepts the offer of the opponent
    void declineDraw();
    void claimDraw();
    void agreeToRematch();
    // ---- Presentation, after a game or in a room for presenting a game. Nothing of it changes the lock.
    bool isPresentationRoom() const { return m_greeting && m_greeting->presentation; }
    // In a room for a presentation, once the host has sent it
    const std::optional<core::Game> &presentedGame() const { return m_presentedGame; }
    // The game that can be presented right now: the presented one, or the last game once it has ended. Null otherwise.
    const core::Game *presentationGame() const;
    const FollowedPresentation &presentation() const { return m_presentation; }
    // startPresentation() would begin one. After a game only if both players have played it.
    bool mayPresent() const;
    // Somebody in the room has not played its last game, so only a room for a presentation can show it.
    bool isStrangerToTheGame() const;
    // All of these do nothing unless the state is Joined. Whoever starts leads, and both see the own analysis.
    void startPresentation();
    void takeControl();
    void handOver();
    void endPresentation();
    // Only here, nothing is sent.
    void lookAround();
    void followAgain();
    // Only as the leader
    void present(const SharedView &view);
    // Results of the game as the source, others as the leader. Sent in parts of kMostEvaluationsPerMessage.
    void share(const std::vector<SharedEvaluation> &evaluations);
    // The app has gone to the background or come back during a presentation.
    void setPaused(bool paused);

    // Gives up the seat at once, in every state but Closed. A running game counts as resigned for the host, but its
    // result stays open here, because the host may have decided something else before.
    void leave();

signals:
    // Anything has changed, except for the running time. All values are final before.
    void changed();
    // From the other app during a presentation, checked against the game. changed() follows.
    void evaluationsReceived(const std::vector<room::SharedEvaluation> &evaluations);

private:
    enum class Phase { Dialing, Opened, Greeted, Joining, Seated };

    void connectToHost();
    void receive(const QByteArray &bytes);
    void loseConnection();
    void dropConnection();
    void close(const std::optional<RoomProblem> &problem);
    void checkTimes();
    // Whether the app was asleep just now
    bool noticeSleep();
    void schedule();
    void send(const PlayerMessage &message);
    void sendIfJoined(const PlayerMessage &message);
    void sendJoin();

    // Return a problem if the message cannot be true or does not belong here.
    std::optional<RoomProblem> handle(const Alive &) { return std::nullopt; }
    std::optional<RoomProblem> handle(const Greeting &greeting);
    std::optional<RoomProblem> handle(const Joined &joined);
    std::optional<RoomProblem> handle(const RoomState &state);
    std::optional<RoomProblem> handle(const MoveRejected &rejected);
    std::optional<RoomProblem> handle(const CheckQuestion &question);
    std::optional<RoomProblem> handle(const FairPlayReport &report);
    std::optional<RoomProblem> handle(const Refused &refused);
    std::optional<RoomProblem> handle(const PresentationState &state);
    std::optional<RoomProblem> handle(const PresentedGame &game);
    std::optional<RoomProblem> handle(const ShowView &show);
    std::optional<RoomProblem> handle(const ShareEvaluations &share);
    std::optional<RoomProblem> handle(const SetPaused &paused);
    bool follow(const GameState &state);

    Dial m_dial;
    Access m_access;
    QString m_name;
    TimeSource &m_time;
    std::unique_ptr<Alarm> m_alarm;
    std::optional<milliseconds> m_alarmAt;

    std::unique_ptr<Connection> m_connection;
    Phase m_phase = Phase::Dialing;
    milliseconds m_heardAt; // by the current connection
    milliseconds m_sentAt{0};
    milliseconds m_hostSeenAt; // by any connection
    std::optional<milliseconds> m_retryAt;
    milliseconds m_retryDelay;
    bool m_isSilent = false;
    bool m_closed = false;
    std::optional<RoomProblem> m_problem;

    std::optional<Greeting> m_greeting;
    int m_seat = 0;
    std::array<std::optional<PlayerState>, 2> m_players;
    milliseconds m_playersAt{0};
    std::optional<FollowedGame> m_game;
    bool m_isResuming; // Until the host has told how the game stands, it counts as running.
    bool m_sendsMoveAgain = false;
    FairPlayWitness m_witness;
    std::optional<FairPlayReport> m_report;
    std::optional<core::Game> m_presentedGame;
    QString m_presentedPgn;
    FollowedPresentation m_presentation;
};

} // namespace room
