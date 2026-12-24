// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/fairplay/app_status.h"
#include "room/protocol/message.h"

namespace room {

// Answers the questions of the FairPlayReferee, on the side of a participant.
class FairPlayWitness
{
public:
    explicit FairPlayWitness(AppStatusReader app);

    void beginGame();
    // Only what the host has confirmed counts, not a move that is still on its way.
    CheckAnswer answer(const CheckQuestion &question, const core::Game &game,
                       const std::optional<ClockTimes> &clock) const;

private:
    AppStatusReader m_app;
    AppStatus m_atStart;
};

} // namespace room
