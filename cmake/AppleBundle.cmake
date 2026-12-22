# SPDX-License-Identifier: GPL-3.0-or-later
# Gemeinsames App-Bundle für macOS und iOS.

set_target_properties(SchachAnalyse PROPERTIES
  MACOSX_BUNDLE TRUE
  MACOSX_BUNDLE_GUI_IDENTIFIER ${APP_ID}
  MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
  MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
)

# Vor dem Signieren ins Bundle legen, danach wäre die Signatur ungültig.
target_sources(SchachAnalyse PRIVATE ${LIZENZTEXTE})
set_source_files_properties(${LIZENZTEXTE} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/lizenzen)
