# SPDX-License-Identifier: GPL-3.0-or-later

add_test(NAME cmake.download_pinned COMMAND "${CMAKE_COMMAND}"
  "-DFOLDER=${CMAKE_CURRENT_BINARY_DIR}/download_pinned" -P "${CMAKE_CURRENT_SOURCE_DIR}/tst_download_pinned.cmake")
set_tests_properties(cmake.download_pinned PROPERTIES TIMEOUT 60)
