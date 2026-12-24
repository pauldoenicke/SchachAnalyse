// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <functional>

namespace room {

// All that the fair play checks ever learn about the app. Never add anything about other programs, windows, files or
// the device.
struct AppStatus
{
    bool analysisLocked = false; // engine, evaluation, coach and other games
    // Since the start of the app, including the time that is just passing. Differences count, not the values.
    int timesInBackground = 0;
    milliseconds timeInBackground{0};
};

// Filled in by the app.
using AppStatusReader = std::function<AppStatus()>;

} // namespace room
