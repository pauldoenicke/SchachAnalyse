// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <string_view>

namespace core {

// The five files of the list as they are: a line with the names of the columns, then ECO, name and moves,
// separated by tabs. core/CMakeLists.txt generates them.
extern const std::array<std::string_view, 5> kOpeningVolumes;

} // namespace core
