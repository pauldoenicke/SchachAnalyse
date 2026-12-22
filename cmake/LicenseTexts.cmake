# SPDX-License-Identifier: GPL-3.0-or-later
# Sets LICENSE_TEXTS: all texts that belong in every package.

configure_file("${PROJECT_SOURCE_DIR}/licenses/QT.txt.in" "${PROJECT_BINARY_DIR}/licenses/QT.txt" @ONLY)
set(LICENSE_TEXTS
  "${PROJECT_SOURCE_DIR}/LICENSE"
  "${PROJECT_SOURCE_DIR}/licenses/LGPL-3.0.txt"
  "${PROJECT_SOURCE_DIR}/licenses/third-party.txt"
  "${PROJECT_BINARY_DIR}/licenses/QT.txt"
)
