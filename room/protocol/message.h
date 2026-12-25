// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/presentation/presented_game.h"
#include "room/presentation/shared_evaluation.h"
#include "room/presentation/shared_view.h"
#include "room/rules/chess_clock.h"
#include "room/rules/game_end.h"
#include "room/rules/time_control.h"

#include <QByteArray>
#include <QString>

#include <array>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// Everything that a host and a participant can tell each other. Each side knows exactly these messages, so any
// change, even an additional field, needs a new kProtocolVersion.
namespace room {

inline constexpr int kProtocolVersion = 2;

// Both sides: "I am still there".
struct Alive { };

// ---- Fair play checks, see room/fairplay/

struct CheckQuestion
{
    QByteArray nonce; // new for every question
};

struct CheckAnswer
{
    QByteArray nonce; // Empty if the answer was nonsense.
    int moves = 0; // that the app knows of
    QByteArray digest = {}; // of nonce, version and these moves
    std::optional<ClockTimes> clock = std::nullopt; // as the app shows it
    bool analysisLocked = true;
    int timesInBackground = 0; // since the start of the game
    milliseconds timeInBackground{0};
};

// What the questions to one player have shown. Hints, no verdict.
struct PlayerChecks
{
    int answered = 0; // in time
    // Normal with a slow connection
    int late = 0;
    int missing = 0; // although the connection worked
    int invalidAnswers = 0; // to no open question, for example an older answer again, or nonsense
    int differentGame = 0; // other moves than the host
    int differentClock = 0;
    int analysisUnlocked = 0;
    int timesInBackground = 0;
    milliseconds timeInBackground{0};

    bool operator==(const PlayerChecks &) const = default;
};

struct FairPlayReport
{
    std::array<PlayerChecks, 2> players; // by core::Color

    bool operator==(const FairPlayReport &) const = default;
};

// ---- Presentation after a game, or of a game that the creator of the room shows, see room/presentation/

// Both sides. Only the leader sends it, the host passes it on to the other player.
struct ShowView
{
    SharedView view;
};

// Both sides. Results of the game come from the app that has started the presentation (source), those of other
// positions from the leader. The host passes them on to the other player.
struct ShareEvaluations
{
    std::vector<SharedEvaluation> evaluations; // at most kMostEvaluationsPerMessage
};

// Both sides: the app is in the background, so its analysis pauses. The host passes it on.
struct SetPaused
{
    bool paused = false;
};

// ---- From a participant to the host

// First message of every connection, apart from Alive.
struct Join
{
    QByteArray secret; // of the invitation
    QString name;
    QByteArray token = {}; // of the own seat when coming back, otherwise empty
};

struct MakeMove
{
    int number; // of half-moves before this one
    std::string uci;
};

struct Resign { };
struct AgreeToDraw { }; // offers a draw or accepts the offer of the opponent
struct DeclineDraw { };
struct ClaimDraw { };
struct AgreeToRematch { }; // The game begins once both agree.
struct Leave { }; // gives up the seat and with it a running game

// Only after the end of a game or in a room for a presentation. Whoever asks leads and shares the analysis.
struct StartPresentation { };
// Both only count if epoch is that of the newest PresentationState, so of two at the same time only the first one does.
struct TakeControl
{
    int epoch = 0;
};
struct HandOver
{
    int epoch = 0;
};
struct EndPresentation { };

using PlayerMessage = std::variant<Alive, CheckAnswer, Join, MakeMove, Resign, AgreeToDraw, DeclineDraw, ClaimDraw,
                                   AgreeToRematch, Leave, StartPresentation, TakeControl, HandOver, EndPresentation,
                                   ShowView, ShareEvaluations, SetPaused>;

// ---- From the host to a participant

// First message of every connection, so that a participant knows what it joins. Only the field "version" has to stay
// the same in every version of the protocol. If it differs, everything else is empty.
struct Greeting
{
    int version = kProtocolVersion;
    std::optional<TimeControl> timeControl = std::nullopt;
    bool fairPlayChecks = false;
    // Only in a room for a presentation, where nobody plays.
    std::optional<PresentationInfo> presentation = std::nullopt;

    bool operator==(const Greeting &) const = default;
};

// Answer to Join
struct Joined
{
    QByteArray token; // the way back to the seat, a secret
    int seat = 0; // 0 or 1
};

struct PlayerState
{
    QString name;
    std::optional<milliseconds> away = std::nullopt; // for how long already
    bool wantsRematch = false;
};

struct GameState
{
    int number = 1; // of the game in this room
    int white = 0; // seat
    int from = 0; // number of the first half-move in moves. Whatever is before that is already known.
    std::vector<std::string> moves = {}; // UCI
    // Only with a clock:
    std::vector<milliseconds> left = {}; // of the player after each of these moves
    std::optional<ClockTimes> clock = std::nullopt; // now
    std::optional<core::Color> drawOffer = std::nullopt; // who offers
    std::optional<GameEnd> end = std::nullopt;
    std::array<QString, 2> names = {}; // by color. A player may have left the room since then.
};

// Comes after every change and when a participant returns.
struct RoomState
{
    std::array<std::optional<PlayerState>, 2> players; // by seat
    std::optional<GameState> game = std::nullopt; // the running or last one in which the receiver has played
};

struct MoveRejected
{
    int number;
};

enum class Refusal {
    WrongSecret,
    TooManyAttempts, // There were too many wrong secrets, nobody can join any more.
    RoomFull,
    InvalidName,
    SeatLost, // The token does not belong to a seat any more.
    Replaced, // Somebody else came back with the same token.
    InvalidMessage,
    RoomClosed,
};

// Last message of the host. Not for single moves, see MoveRejected.
struct Refused
{
    Refusal reason;
};

// After every change of the presentation, to both, and as the answer to a request that does not count, to the one who
// has sent it.
struct PresentationState
{
    bool active = false;
    int leader = 0; // seat
    int source = 0; // seat of the app whose analysis both see
    int epoch = 0; // grows with every change of the leader
    // Grows whenever a player comes back. Leader and source then send their state again.
    int audience = 0;
    std::optional<int> endedBy = std::nullopt; // seat, after the end of the last presentation

    bool operator==(const PresentationState &) const = default;
};

// In a room for a presentation, right after Joined
struct PresentedGame
{
    QString pgn; // see readPresentedGame()
};

using HostMessage = std::variant<Alive, CheckQuestion, FairPlayReport, Greeting, Joined, RoomState, MoveRejected,
                                 Refused, PresentationState, PresentedGame, ShowView, ShareEvaluations, SetPaused>;

} // namespace room
