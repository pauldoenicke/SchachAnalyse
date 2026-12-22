// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <optional>
#include <string>
#include <string_view>

namespace core {

// Empty if text is not a legal move in this position.
std::optional<Move> readUci(const Position &position, std::string_view text);

std::string writeUci(const Move &move);

} // namespace core
