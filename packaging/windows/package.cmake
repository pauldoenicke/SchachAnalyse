# SPDX-License-Identifier: GPL-3.0-or-later

if(NOT MINGW)
  message(FATAL_ERROR "Please build with MinGW on Windows: "
    "A GPL package must not include the MSVC runtime.")
endif()

set_target_properties(SchachAnalyse PROPERTIES WIN32_EXECUTABLE TRUE)
target_sources(SchachAnalyse PRIVATE "${CMAKE_CURRENT_LIST_DIR}/app.rc")

install(TARGETS SchachAnalyse)
install(PROGRAMS ${STOCKFISH_PROGRAM} DESTINATION libexec/schachanalyse)
install(FILES ${LICENSE_TEXTS} DESTINATION licenses)
# windeployqt adds the MinGW runtime on its own.
# Qt Quick renders with Direct3D 11 here. That needs neither Mesa (opengl32sw.dll) nor the
# shader compiler for Direct3D 12. Qt loads d3dcompiler_47.dll only from the system, which
# has included it since Windows 8.1.
set(BUNDLE_QT_OPTIONS
  DEPLOY_TOOL_OPTIONS --no-opengl-sw --no-system-dxc-compiler --no-system-d3d-compiler
)
include(BundleQt)

set(CPACK_GENERATOR INNOSETUP)
set(PACKAGE_TARGET windows-x64)
# The installer recognizes the previous version by this. By default it contains the version number.
set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY ${APP_ID})
set(CPACK_PACKAGE_INSTALL_DIRECTORY ${PROJECT_NAME})
set(CPACK_PACKAGE_EXECUTABLES SchachAnalyse SchachAnalyse)
set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER .)
set(CPACK_INNOSETUP_RUN_EXECUTABLES SchachAnalyse)
set(CPACK_INNOSETUP_LANGUAGES german)
set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_CURRENT_LIST_DIR}/app.ico")
# The app can open PGN files. Explorer has to be told that the types of files have changed.
set(CPACK_INNOSETUP_EXTRA_SCRIPTS "${CMAKE_CURRENT_LIST_DIR}/file-types.iss")
set(CPACK_INNOSETUP_SETUP_ChangesAssociations yes)
# The GPL does not require users to accept it.
set(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON)
include(Installer)
