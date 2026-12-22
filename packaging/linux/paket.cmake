# SPDX-License-Identifier: GPL-3.0-or-later

install(TARGETS SchachAnalyse)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/${APP_ID}.desktop" DESTINATION share/applications)
install(FILES "${PROJECT_SOURCE_DIR}/assets/icons/app.svg"
  DESTINATION share/icons/hicolor/scalable/apps RENAME ${APP_ID}.svg)
install(FILES ${LIZENZTEXTE} DESTINATION share/doc/schachanalyse)

set(QT_MITLIEFERN_OPTIONEN
  # Qt liefert sonst nur X11 mit.
  INCLUDE_PLUGINS qwayland
  # Diese Bibliotheken braucht Qt unter X11, auf vielen Systemen fehlen sie aber.
  POST_INCLUDE_REGEXES
    "/libxcb-(cursor|icccm|image|keysyms|render-util|util)[.]so" "/libxkbcommon-x11[.]so"
)
include(QtMitliefern)

set(CPACK_GENERATOR AppImage)
set(PAKET_ZIEL linux-x86_64)
# CPack vergleicht den Namen mit dem Eintrag "Icon" der .desktop-Datei.
set(CPACK_PACKAGE_ICON ${APP_ID}.svg)
include(Installer)
