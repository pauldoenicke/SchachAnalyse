// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/fairplay/witness.h"

#include "room/fairplay/game_digest.h"

#include <utility>

namespace room {

FairPlayWitness::FairPlayWitness(AppStatusReader app) : m_app(std::move(app)) { }

void FairPlayWitness::beginGame()
{
    m_atStart = m_app();
}

CheckAnswer FairPlayWitness::answer(const CheckQuestion &question, const core::Game &game,
                                    const std::optional<ClockTimes> &clock) const
{
    const AppStatus app = m_app();
    CheckAnswer answer{question.nonce};
    answer.moves = movesPlayed(game);
    answer.digest = gameDigest(question.nonce, game, answer.moves);
    answer.clock = clock;
    answer.analysisLocked = app.analysisLocked;
    answer.timesInBackground = app.timesInBackground - m_atStart.timesInBackground;
    answer.timeInBackground = app.timeInBackground - m_atStart.timeInBackground;
    return answer;
}

} // namespace room
