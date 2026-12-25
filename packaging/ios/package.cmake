# SPDX-License-Identifier: GPL-3.0-or-later
# The workflow packs the .ipa directly from the build folder.

include(AppleBundle)
set(icons "${CMAKE_CURRENT_LIST_DIR}/Assets.xcassets")
target_sources(OwlMate PRIVATE "${icons}")
set_source_files_properties("${icons}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(OwlMate PROPERTIES
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
  # Qt still adds its launch screen and enters its name here.
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_LIST_DIR}/Info.plist.in"
)

target_sources(OwlMate PRIVATE "${STOCKFISH_NET_FILE}")
set_source_files_properties("${STOCKFISH_NET_FILE}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
