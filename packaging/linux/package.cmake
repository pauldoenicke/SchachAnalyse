# SPDX-License-Identifier: GPL-3.0-or-later

install(TARGETS SchachAnalyse)
install(PROGRAMS ${STOCKFISH_PROGRAM} DESTINATION libexec/schachanalyse)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/${APP_ID}.desktop" DESTINATION share/applications)
install(FILES "${PROJECT_SOURCE_DIR}/assets/icons/app.svg"
  DESTINATION share/icons/hicolor/scalable/apps RENAME ${APP_ID}.svg)
install(FILES ${LICENSE_TEXTS} DESTINATION share/doc/schachanalyse)

set(BUNDLE_QT_OPTIONS
  # By default Qt only includes X11.
  INCLUDE_PLUGINS qwayland
  # Qt needs these libraries on X11, but many systems lack them.
  POST_INCLUDE_REGEXES
    "/libxcb-(cursor|icccm|image|keysyms|render-util|util)[.]so" "/libxkbcommon-x11[.]so"
)
include(BundleQt)

set(CPACK_GENERATOR AppImage)
set(PACKAGE_TARGET linux-x86_64)
# CPack compares the name with the "Icon" entry of the .desktop file.
set(CPACK_PACKAGE_ICON ${APP_ID}.svg)
include(Installer)
