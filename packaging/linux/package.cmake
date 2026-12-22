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

# Qt loads OpenSSL for https only at runtime, so its script does not notice this dependency. Qt 6.12
# needs version 3, which newer systems no longer have.
if(NOT QT6_INSTALL_PREFIX STREQUAL "/usr")
  foreach(name libcrypto.so.3 libssl.so.3)
    find_library(${name}_FILE ${name})
    if(${name}_FILE)
      file(REAL_PATH "${${name}_FILE}" file)
      install(PROGRAMS "${file}" DESTINATION lib RENAME ${name})
    else()
      message(WARNING "${name} is missing. Packages from this build cannot connect to Chess.com.")
    endif()
  endforeach()
  # Otherwise libssl could load the libcrypto of the system, although the versions have to match.
  find_program(PATCHELF patchelf)
  if(PATCHELF AND libssl.so.3_FILE)
    install(CODE "execute_process(COMMAND \"${PATCHELF}\" --set-rpath \$ORIGIN
      \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/lib/libssl.so.3\" COMMAND_ERROR_IS_FATAL ANY)")
  else()
    message(WARNING "patchelf is missing. It is needed for packages.")
  endif()
endif()

set(CPACK_GENERATOR AppImage)
set(PACKAGE_TARGET linux-x86_64)
# CPack compares the name with the "Icon" entry of the .desktop file.
set(CPACK_PACKAGE_ICON ${APP_ID}.svg)
include(Installer)
