# SPDX-License-Identifier: GPL-3.0-or-later
# The workflow packs the .ipa directly from the build folder.

include(AppleBundle)
set(icons "${CMAKE_CURRENT_LIST_DIR}/Assets.xcassets")
target_sources(SchachAnalyse PRIVATE "${icons}")
set_source_files_properties("${icons}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(SchachAnalyse PROPERTIES
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon)

target_sources(SchachAnalyse PRIVATE "${STOCKFISH_NET_FILE}")
set_source_files_properties("${STOCKFISH_NET_FILE}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
