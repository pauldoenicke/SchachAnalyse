// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/connection/connection.h"
#include "room/fairplay/referee.h"
#include "room/host/room_terms.h"
#include "room/presentation/presentation_rules.h"
#include "room/protocol/message.h"
#include "room/rules/live_game.h"
#include "room/time/time_source.h"

#include <QObject>

#include <array>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace room {

// Holds a room with two seats and the only valid state of their game. Both players are participants with a connection,
// also the one in the same app, so this object works in a server just as well. The room exists as long as the object.
//
// - The first game begins once both seats are taken, every further one once both agree to a rematch.
// - During a game a seat belongs to its player, who comes back to it with a token. Otherwise somebody with the
//   invitation can take the seat of a player who is away.
// - After a game, or in a room for presenting a game, the players can look at it together. The host passes on what the
//   leader shows, but never during a game.
// - The clock never stops for somebody who is away. After kAbsenceLimit the game is lost.
// - Whoever takes a free seat after a game sees nothing of that game. The next one begins once both want a rematch.
class RoomHost : public QObject
{
    Q_OBJECT

public:
    // isValid() has to be true for the time control. time has to live longer than this object.
    RoomHost(const RoomTerms &terms, const QByteArray &secret, TimeSource &time, QObject *parent = nullptr);
    // Tells the participants that the room is closed.
    ~RoomHost() override;

    // For every connection that somebody has made to the room. It has to be open already.
    void add(std::unique_ptr<Connection> connection);

private:
    struct Link
    {
        quint64 number; // Later connections have higher ones.
        std::unique_ptr<Connection> connection;
        milliseconds heardAt;
        milliseconds sentAt;
        std::optional<int> seat = std::nullopt;
        bool refused = false; // waits for the other side to close
    };
    struct Seat
    {
        QString name;
        QByteArray token;
        Link *link = nullptr;
        quint64 newestLink = 0; // number of the last connection that led to this seat
        std::optional<milliseconds> awaySince = std::nullopt;
        bool hostSlept = false; // since the player was last heard
        bool wantsRematch = false;
        bool hasPlayed = false; // m_game is a game of this player, not of somebody before
        int movesSent = 0;
        bool stateIsOld = true;
        bool reportSent = false;
        bool presentationIsOld = false;
    };

    void readTime();
    void receive(Link *link, const QByteArray &bytes);
    void drop(Link *link);

    void handle(Link *link, const Join &join);
    void handle(Link *link, const MakeMove &move);
    void handle(Link *link, const CheckAnswer &answer);
    void handle(Link *link, const Resign &);
    void handle(Link *link, const AgreeToDraw &);
    void handle(Link *link, const DeclineDraw &);
    void handle(Link *link, const ClaimDraw &);
    void handle(Link *link, const AgreeToRematch &);
    void handle(Link *link, const Leave &);
    void handle(Link *, const Alive &) { }
    void handle(Link *link, const StartPresentation &);
    void handle(Link *link, const TakeControl &take);
    void handle(Link *link, const HandOver &handOver);
    void handle(Link *link, const EndPresentation &);
    void handle(Link *link, const ShowView &show);
    void handle(Link *link, const ShareEvaluations &share);
    void handle(Link *link, const SetPaused &paused);

    std::variant<int, Refusal> seatFor(const Join &join);
    void sitDown(Link *link, int seat);
    void refuse(Link *link, Refusal reason);
    void standUp(Link *link);

    // What is due at this moment
    void checkTimes();
    void setAway(int seat);
    void startGameIfReady();
    void sendNews();
    void sendState(int seat);
    void send(Link *link, const HostMessage &message);
    void schedule();

    bool isPlaying() const { return m_game && !m_game->end(); }
    // The game that can be presented now, if any
    const core::Game *presentedGame() const;
    bool mayPresent() const;
    void presentationChanged(std::optional<int> onlyFor = std::nullopt);
    // To the other player, if there is a connection
    void relay(Link *from, const HostMessage &message);
    core::Color colorOf(int seat) const;
    void stateChanged();

    RoomTerms m_terms;
    QByteArray m_secret;
    int m_wrongSecrets = 0;

    TimeSource &m_time;
    std::unique_ptr<Alarm> m_alarm;
    std::optional<milliseconds> m_alarmAt; // Like m_now
    milliseconds m_now{0}; // without the time during which this device slept
    milliseconds m_realNow;
    milliseconds m_slept;

    quint64 m_linkCount = 0;
    std::vector<std::unique_ptr<Link>> m_links;
    std::array<std::optional<Seat>, 2> m_seats;

    std::optional<LiveGame> m_game; // the running or last one
    int m_gameNumber = 0;
    int m_whiteSeat = 0;
    std::array<QString, 2> m_names; // of the players of this game, by color
    std::optional<FairPlayReferee> m_referee; // during a game with checks
    std::optional<FairPlayReport> m_report; // of the last game

    std::optional<core::Game> m_presented; // in a room for a presentation
    bool m_isBroken = false; // The presented game could not be read, so nobody can join.
    PresentationRules m_presentation;
};

} // namespace room
