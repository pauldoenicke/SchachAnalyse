# SPDX-License-Identifier: GPL-3.0-or-later

include(AppleBundle)
set(icon "${CMAKE_CURRENT_LIST_DIR}/app.icns")
target_sources(SchachAnalyse PRIVATE "${icon}")
set_source_files_properties("${icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(SchachAnalyse PROPERTIES MACOSX_BUNDLE_ICON_FILE app.icns)

install(TARGETS SchachAnalyse BUNDLE DESTINATION .)
include(BundleQt)

set(CPACK_GENERATOR DragNDrop)
set(PACKAGE_TARGET macos-universal)
include(Installer)
