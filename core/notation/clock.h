// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>
#include <optional>
#include <string>

namespace core {

// Removes the first [%clk h:mm:ss] from the comment and returns the time.
std::optional<std::chrono::milliseconds> takeClock(std::string &comment);

std::string writeClock(std::chrono::milliseconds time);

} // namespace core
