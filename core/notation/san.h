// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <optional>
#include <string>
#include <string_view>

namespace core {

enum class SanError {
    None,
    Malformed, // not a move in algebraic notation
    Illegal,
    Ambiguous, // Several moves match, or the promotion piece is missing.
};

struct SanResult
{
    std::optional<Move> move;
    SanError error = SanError::None;
};

// Also accepts 0-0, missing or wrong marks for captures and checks, long notation such as e2-e4
// and appended annotations such as !? or $5.
SanResult readSan(const Position &position, std::string_view text);

// Empty if the move is not legal.
std::string writeSan(const Position &position, const Move &move);

} // namespace core
