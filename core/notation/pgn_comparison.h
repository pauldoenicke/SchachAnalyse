// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace core {

// Whether the written PGN still has everything of the original one: all headers, all words of the comments, all
// annotation glyphs and at least as many moves. Clock times and FEN only have to mean the same. If in doubt, the
// answer is no. Both have to be readable without issues, this only finds what readPgn() leaves out on purpose.
bool keepsEverything(std::string_view original, std::string_view written);

} // namespace core
