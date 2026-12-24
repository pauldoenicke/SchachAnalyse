// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

// Times that both sides rely on. A change needs a new kProtocolVersion.
namespace room {

using namespace std::chrono_literals;

// Whoever has sent nothing for this long says that it is still there.
inline constexpr milliseconds kAliveInterval = 5s;
// Whoever has not been heard for this long counts as away.
inline constexpr milliseconds kSilenceLimit = 15s;
// After this long without a word, the connection is given up, even if it does not call itself lost.
inline constexpr milliseconds kDeadLimit = 60s;
// Whoever is away for this long loses the running game.
inline constexpr milliseconds kAbsenceLimit = 5min;
// Between two questions of the fair play checks.
inline constexpr milliseconds kQuestionInterval = 20s;
// An answer that takes longer counts as late, or as missing at the end of the game. Longer than kSilenceLimit, so
// that a broken connection is noticed first.
inline constexpr milliseconds kAnswerLimit = 30s;

} // namespace room
