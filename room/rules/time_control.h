// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

namespace room {

struct TimeControl
{
    milliseconds initial;
    milliseconds increment{0}; // after every move, except for the first one of White

    bool operator==(const TimeControl &) const = default;
};

// From one second to three hours, and at most three minutes for every move
constexpr bool isValid(const TimeControl &control)
{
    using namespace std::chrono_literals;
    return control.initial >= 1s && control.initial <= 3h && control.increment >= 0s && control.increment <= 3min;
}

} // namespace room
