// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

namespace room {

inline constexpr int kLongestNickname = 20; // characters

// Names come from strangers. Refuses empty and long ones, and characters that are invisible or change the direction
// of the text around them.
bool isNickname(const QString &name);

} // namespace room
