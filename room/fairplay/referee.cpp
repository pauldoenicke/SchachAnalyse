// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/fairplay/referee.h"

#include "room/access/secret.h"
#include "room/fairplay/game_digest.h"
#include "room/protocol/timing.h"

#include <algorithm>
#include <limits>

namespace room {

namespace {

// On top of the time that question and answer took
constexpr milliseconds kClockTolerance = 2s;

bool isSameGame(const CheckAnswer &answer, int movesAtQuestion, const core::Game &game)
{
    // The state before the question has already arrived, newer moves may still be on their way.
    return answer.moves >= movesAtQuestion && answer.moves <= movesPlayed(game)
        && answer.digest == gameDigest(answer.nonce, game, answer.moves);
}

bool isSameClock(const CheckAnswer &answer, const LiveGame &live, milliseconds roundTrip, milliseconds now)
{
    if (answer.clock.has_value() != live.clock().has_value())
        return false;
    if (!answer.clock)
        return true;
    const auto isClose = [&](core::Color color, milliseconds expected) {
        const milliseconds difference = (*answer.clock)[static_cast<std::size_t>(color)] - expected;
        return std::chrono::abs(difference) <= roundTrip + kClockTolerance;
    };
    const core::Game &game = live.game();
    if (answer.moves == movesPlayed(game)) {
        return isClose(core::Color::White, live.clock()->left(core::Color::White, now))
            && isClose(core::Color::Black, live.clock()->left(core::Color::Black, now));
    }
    if (answer.moves == 0)
        return true;
    // Moves are on their way. The clock of the player who made the last known one stood still since then.
    const core::Game::Node &last = game.node(game.mainLine()[static_cast<std::size_t>(answer.moves)]);
    return isClose(otherColor(last.position.sideToMove()), *last.annotation.clock);
}

// Adds what is new in a counter that starts at zero again when the app does. Whatever a changed app sends, the sum
// stays small enough for the report.
qint64 sum(qint64 sumSoFar, qint64 reportedBefore, qint64 reported)
{
    const qint64 added = reported >= reportedBefore ? reported - reportedBefore : reported;
    return std::min<qint64>(sumSoFar + added, std::numeric_limits<qint32>::max());
}

} // namespace

FairPlayReferee::FairPlayReferee(milliseconds now) : m_players{Player{{}, now}, Player{{}, now}} { }

milliseconds FairPlayReferee::nextQuestionAt(core::Color player) const
{
    return m_players[static_cast<std::size_t>(player)].nextQuestionAt;
}

CheckQuestion FairPlayReferee::ask(core::Color color, const LiveGame &game, milliseconds now)
{
    Player &player = of(color);
    player.nextQuestionAt = now + kQuestionInterval;
    player.open.push_back({createSecret(), now, movesPlayed(game.game())});
    return {player.open.back().nonce};
}

void FairPlayReferee::check(core::Color color, const CheckAnswer &answer, const LiveGame &game, milliseconds now)
{
    Player &player = of(color);
    PlayerChecks &checks = player.checks;
    const auto question = std::find_if(player.open.begin(), player.open.end(),
                                       [&](const Question &open) { return open.nonce == answer.nonce; });
    if (question == player.open.end()) {
        ++checks.invalidAnswers;
        return;
    }
    const milliseconds roundTrip = now - question->askedAt;
    ++(roundTrip < kAnswerLimit ? checks.answered : checks.late);
    if (!isSameGame(answer, question->movesPlayed, game.game()))
        ++checks.differentGame;
    else if (!isSameClock(answer, game, roundTrip, now))
        ++checks.differentClock;
    if (!answer.analysisLocked)
        ++checks.analysisUnlocked;
    checks.timesInBackground = static_cast<int>(
        sum(checks.timesInBackground, player.timesInBackground, answer.timesInBackground));
    checks.timeInBackground = milliseconds(
        sum(checks.timeInBackground.count(), player.timeInBackground.count(), answer.timeInBackground.count()));
    player.timesInBackground = answer.timesInBackground;
    player.timeInBackground = answer.timeInBackground;
    player.open.erase(question);
}

void FairPlayReferee::excuse(core::Color player, milliseconds now)
{
    for (Question &question : of(player).open)
        question.excused = question.excused || now - question.askedAt < kAnswerLimit;
}

void FairPlayReferee::addSleep(milliseconds duration)
{
    for (Player &player : m_players) {
        for (Question &question : player.open) {
            question.askedAt -= duration;
            question.excused = true;
        }
    }
}

void FairPlayReferee::forgetQuestions(core::Color color, milliseconds now)
{
    Player &player = of(color);
    for (const Question &question : player.open) {
        if (!question.excused && now - question.askedAt >= kAnswerLimit)
            ++player.checks.missing;
    }
    player.open.clear();
    player.nextQuestionAt = now;
}

FairPlayReport FairPlayReferee::finish(milliseconds now)
{
    forgetQuestions(core::Color::White, now);
    forgetQuestions(core::Color::Black, now);
    return {{m_players[0].checks, m_players[1].checks}};
}

bool hasHints(const PlayerChecks &checks)
{
    return checks.missing || checks.invalidAnswers || checks.differentGame || checks.differentClock
        || checks.analysisUnlocked || checks.timesInBackground;
}

} // namespace room
