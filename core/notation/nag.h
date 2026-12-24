// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <iterator>
#include <optional>
#include <string_view>

namespace core {

constexpr int kNovelty = 146; // the NAG that ChessBase and others use for "N"

// Number of an annotation glyph such as !?
constexpr std::optional<int> nagFromSymbol(std::string_view symbol)
{
    constexpr std::string_view kSymbols[] = {"!", "?", "!!", "??", "!?", "?!"};
    for (std::size_t i = 0; i < std::size(kSymbols); ++i) {
        if (symbol == kSymbols[i])
            return static_cast<int>(i) + 1;
    }
    return std::nullopt;
}

} // namespace core
