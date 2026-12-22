# SPDX-License-Identifier: GPL-3.0-or-later

set_target_properties(SchachAnalyse PROPERTIES WIN32_EXECUTABLE TRUE)
target_sources(SchachAnalyse PRIVATE "${CMAKE_CURRENT_LIST_DIR}/app.rc")

install(TARGETS SchachAnalyse)
install(FILES ${LIZENZTEXTE} DESTINATION lizenzen)
# Die Laufzeit von MSVC kommt als DLL neben die App, nicht als eigener Installer.
include(InstallRequiredSystemLibraries)
set(QT_MITLIEFERN_OPTIONEN
  NO_COMPILER_RUNTIME
  # Qt Quick zeichnet hier mit Direct3D 11. Mesa (opengl32sw.dll) und den Shader-Compiler
  # für Direct3D 12 braucht es dafür nicht.
  DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-dxc-compiler
)
include(QtMitliefern)

set(CPACK_GENERATOR INNOSETUP)
set(PAKET_ZIEL windows-x64)
# Daran erkennt der Installer die Vorversion. Ohne Angabe steckt die Versionsnummer darin.
set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY ${APP_ID})
set(CPACK_PACKAGE_INSTALL_DIRECTORY ${PROJECT_NAME})
set(CPACK_PACKAGE_EXECUTABLES SchachAnalyse SchachAnalyse)
set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER .)
set(CPACK_INNOSETUP_RUN_EXECUTABLES SchachAnalyse)
set(CPACK_INNOSETUP_LANGUAGES german)
set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_CURRENT_LIST_DIR}/app.ico")
# Die GPL verlangt keine Zustimmung zur Nutzung.
set(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON)
include(Installer)
