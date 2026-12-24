// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/protocol/message.h"
#include "room/rules/live_game.h"

#include <array>
#include <vector>

namespace room {

// Asks both players during one game and notes what does not fit, on the side of the host. Never changes the game.
// Only the host has the notes, so both players get the same report.
//
// The caller sends the current state of the game right before every question. The clock in the answer is then at most
// as old as the question.
class FairPlayReferee
{
public:
    explicit FairPlayReferee(milliseconds now);

    milliseconds nextQuestionAt(core::Color player) const;
    CheckQuestion ask(core::Color player, const LiveGame &game, milliseconds now);
    void check(core::Color player, const CheckAnswer &answer, const LiveGame &game, milliseconds now);

    // The player cannot be heard at the moment, so new questions do not count as missing.
    void excuse(core::Color player, milliseconds now);
    // The device of the host was asleep for this long, while the time of the game stood still. The apps have gone on,
    // so open questions took longer than it seems.
    void addSleep(milliseconds duration);
    // The connection is gone, and with it all open questions. The next one follows as soon as the player is back.
    void forgetQuestions(core::Color player, milliseconds now);

    FairPlayReport finish(milliseconds now);

private:
    struct Question
    {
        QByteArray nonce;
        milliseconds askedAt;
        int movesPlayed;
        bool excused = false;
    };
    struct Player
    {
        std::vector<Question> open;
        milliseconds nextQuestionAt;
        PlayerChecks checks = {};
        // As last reported. After a restart, the app counts from zero again.
        int timesInBackground = 0;
        milliseconds timeInBackground{0};
    };

    Player &of(core::Color color) { return m_players[static_cast<std::size_t>(color)]; }

    std::array<Player, 2> m_players;
};

// Is there anything that a player might want to talk about? A slow connection is not.
bool hasHints(const PlayerChecks &checks);

} // namespace room
