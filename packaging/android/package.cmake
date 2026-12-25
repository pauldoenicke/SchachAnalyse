# SPDX-License-Identifier: GPL-3.0-or-later

# versionCode must increase with every version and be at least 1: MMMmmmppp + 1,
# so 1.2.3 -> 1002004. Unique as long as minor and patch stay below 1000.
if(PROJECT_VERSION_MINOR GREATER 999 OR PROJECT_VERSION_PATCH GREATER 999)
  message(FATAL_ERROR "Minor and patch must stay below 1000 for the versionCode.")
endif()
math(EXPR version_code
  "${PROJECT_VERSION_MAJOR} * 1000000 + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH} + 1")

# Qt copies this folder into the APK, where the license texts are in assets/licenses.
set(android_package "${CMAKE_CURRENT_BINARY_DIR}/android-package")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/res" "${CMAKE_CURRENT_LIST_DIR}/src" "${CMAKE_CURRENT_LIST_DIR}/AndroidManifest.xml"
  DESTINATION "${android_package}")
# Otherwise changes of these files would only arrive after configuring again by hand.
file(GLOB_RECURSE android_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*" "${CMAKE_CURRENT_LIST_DIR}/AndroidManifest.xml")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${android_sources})
file(COPY ${LICENSE_TEXTS} "${PROJECT_SOURCE_DIR}/licenses/third-party-android.txt"
  DESTINATION "${android_package}/assets/licenses")
# Android only starts programs from the folder for native libraries, hence name and place.
configure_file("${STOCKFISH_PROGRAM}" "${android_package}/libs/${CMAKE_ANDROID_ARCH_ABI}/libstockfish.so" COPYONLY)

# For https. Android itself offers apps no such library.
include(AndroidOpenSsl)
add_dependencies(OwlMate AndroidOpenSsl)

set_target_properties(OwlMate PROPERTIES
  QT_ANDROID_EXTRA_LIBS "${ANDROID_OPENSSL_LIBRARIES}"
  QT_ANDROID_PACKAGE_NAME ${APP_ID}
  QT_ANDROID_PACKAGE_SOURCE_DIR "${android_package}"
  QT_ANDROID_APP_NAME "OwlMate"
  QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
  # Otherwise Stockfish would stay compressed inside the APK and could not be started.
  QT_ANDROID_LEGACY_PACKAGING TRUE
  QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
  QT_ANDROID_VERSION_CODE ${version_code}
  # Android 10: the official Stockfish is built for it.
  QT_ANDROID_MIN_SDK_VERSION 29
  # Newest version supported by Qt 6.12. Without it, Qt would compile against the highest
  # installed one, which includes betas on the GitHub machines.
  QT_ANDROID_TARGET_SDK_VERSION 37
  QT_ANDROID_COMPILE_SDK_VERSION 37.0
)
