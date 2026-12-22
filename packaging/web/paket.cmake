# SPDX-License-Identifier: GPL-3.0-or-later
# The workflow packs the ZIP from the install folder.

set(ausgabe "$<TARGET_FILE_DIR:SchachAnalyse>")
install(FILES
  "${ausgabe}/SchachAnalyse.js"
  "${ausgabe}/SchachAnalyse.wasm"
  "${ausgabe}/qtloader.js"
  "${CMAKE_CURRENT_LIST_DIR}/index.html"
  "${PROJECT_SOURCE_DIR}/assets/icons/app.svg"
  DESTINATION .
)
install(FILES ${LIZENZTEXTE} DESTINATION lizenzen)
