// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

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

inline constexpr int kProtocolVersion = 1;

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

using PlayerMessage = std::variant<Alive, CheckAnswer, Join, MakeMove, Resign, AgreeToDraw, DeclineDraw, ClaimDraw,
                                   AgreeToRematch, Leave>;

// ---- From the host to a participant

// First message of every connection, so that a participant knows what it joins. Only the field "version" has to stay
// the same in every version of the protocol. If it differs, everything else is empty.
struct Greeting
{
    int version = kProtocolVersion;
    std::optional<TimeControl> timeControl = std::nullopt;
    bool fairPlayChecks = false;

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

using HostMessage = std::variant<Alive, CheckQuestion, FairPlayReport, Greeting, Joined, RoomState, MoveRejected,
                                 Refused>;

} // namespace room
