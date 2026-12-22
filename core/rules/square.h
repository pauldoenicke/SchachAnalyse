// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace core {

// a1 = 0, b1 = 1, … h8 = 63
struct Square
{
    std::uint8_t index = 0;

    static constexpr Square at(int file, int rank)
    {
        return Square{static_cast<std::uint8_t>(rank * 8 + file)};
    }

    // Both from 0 to 7
    constexpr int file() const { return index % 8; }
    constexpr int rank() const { return index / 8; }

    bool operator==(const Square &) const = default;
};

} // namespace core
