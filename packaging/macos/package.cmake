# SPDX-License-Identifier: GPL-3.0-or-later

include(AppleBundle)
set(icon "${CMAKE_CURRENT_LIST_DIR}/app.icns")
target_sources(SchachAnalyse PRIVATE "${icon}")
set_source_files_properties("${icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(SchachAnalyse PROPERTIES
  MACOSX_BUNDLE_ICON_FILE app.icns
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_LIST_DIR}/Info.plist.in"
)

# Not into Contents/MacOS, where macdeployqt would sign it again. The Intel slice reads the
# network from the ARM slice at a fixed file offset, which a new signature would shift.
if(BUNDLE_STOCKFISH)
  target_sources(SchachAnalyse PRIVATE "${STOCKFISH_PROGRAM}")
  set_source_files_properties("${STOCKFISH_PROGRAM}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()

install(TARGETS SchachAnalyse BUNDLE DESTINATION .)
include(BundleQt)

set(CPACK_GENERATOR DragNDrop)
set(PACKAGE_TARGET macos-universal)
include(Installer)
