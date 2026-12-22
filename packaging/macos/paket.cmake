# SPDX-License-Identifier: GPL-3.0-or-later

include(AppleBundle)
set(symbol "${CMAKE_CURRENT_LIST_DIR}/app.icns")
target_sources(SchachAnalyse PRIVATE "${symbol}")
set_source_files_properties("${symbol}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(SchachAnalyse PROPERTIES MACOSX_BUNDLE_ICON_FILE app.icns)

install(TARGETS SchachAnalyse BUNDLE DESTINATION .)
include(QtMitliefern)

set(CPACK_GENERATOR DragNDrop)
set(PAKET_ZIEL macos-universal)
include(Installer)
