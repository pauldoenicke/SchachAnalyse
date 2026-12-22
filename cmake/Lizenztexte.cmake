# SPDX-License-Identifier: GPL-3.0-or-later
# Setzt LIZENZTEXTE: alle Texte, die in jedes Paket gehören.

configure_file("${PROJECT_SOURCE_DIR}/licenses/QT.txt.in" "${PROJECT_BINARY_DIR}/lizenzen/QT.txt" @ONLY)
set(LIZENZTEXTE
  "${PROJECT_SOURCE_DIR}/LICENSE"
  "${PROJECT_SOURCE_DIR}/licenses/LGPL-3.0.txt"
  "${PROJECT_SOURCE_DIR}/licenses/drittanbieter.txt"
  "${PROJECT_BINARY_DIR}/lizenzen/QT.txt"
)
