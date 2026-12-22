# SPDX-License-Identifier: GPL-3.0-or-later
# Shared app bundle for macOS and iOS.

set_target_properties(SchachAnalyse PROPERTIES
  MACOSX_BUNDLE TRUE
  MACOSX_BUNDLE_GUI_IDENTIFIER ${APP_ID}
  MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
  MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
)

# Add to the bundle before signing, afterwards the signature would be invalid.
target_sources(SchachAnalyse PRIVATE ${LICENSE_TEXTS})
set_source_files_properties(${LICENSE_TEXTS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/licenses)
