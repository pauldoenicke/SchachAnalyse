# SPDX-License-Identifier: GPL-3.0-or-later
# The workflow packs the ZIP from the install folder.

set(output "$<TARGET_FILE_DIR:SchachAnalyse>")
install(FILES
  "${output}/SchachAnalyse.js"
  "${output}/SchachAnalyse.wasm"
  "${output}/qtloader.js"
  "${CMAKE_CURRENT_LIST_DIR}/index.html"
  "${PROJECT_SOURCE_DIR}/assets/icons/app.svg"
  DESTINATION .
)
install(DIRECTORY "${STOCKFISH_WEB_FOLDER}" DESTINATION .)
install(FILES ${LICENSE_TEXTS} DESTINATION licenses)
