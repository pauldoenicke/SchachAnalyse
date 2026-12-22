// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace core {

enum class Result { Open, WhiteWins, BlackWins, Draw };

constexpr std::string_view toText(Result result)
{
    switch (result) {
    case Result::WhiteWins: return "1-0";
    case Result::BlackWins: return "0-1";
    case Result::Draw: return "1/2-1/2";
    case Result::Open: break;
    }
    return "*";
}

} // namespace core
