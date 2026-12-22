# SPDX-License-Identifier: GPL-3.0-or-later
# Die .ipa packt der Workflow direkt aus dem Build-Ordner.

include(AppleBundle)
set(symbole "${CMAKE_CURRENT_LIST_DIR}/Assets.xcassets")
target_sources(SchachAnalyse PRIVATE "${symbole}")
set_source_files_properties("${symbole}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_target_properties(SchachAnalyse PROPERTIES
  XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon)
