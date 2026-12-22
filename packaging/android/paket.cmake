# SPDX-License-Identifier: GPL-3.0-or-later

# versionCode muss mit jeder Version steigen und mindestens 1 sein: MMMmmmppp + 1,
# also 1.2.3 -> 1002004. Eindeutig, solange Minor und Patch unter 1000 bleiben.
if(PROJECT_VERSION_MINOR GREATER 999 OR PROJECT_VERSION_PATCH GREATER 999)
  message(FATAL_ERROR "Minor und Patch müssen für den versionCode unter 1000 bleiben.")
endif()
math(EXPR version_code
  "${PROJECT_VERSION_MAJOR} * 1000000 + ${PROJECT_VERSION_MINOR} * 1000 + ${PROJECT_VERSION_PATCH} + 1")

# Qt kopiert diesen Ordner in die APK, die Lizenztexte liegen dort unter assets/lizenzen.
set(android_paket "${CMAKE_CURRENT_BINARY_DIR}/android-paket")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/res" DESTINATION "${android_paket}")
file(COPY ${LIZENZTEXTE} DESTINATION "${android_paket}/assets/lizenzen")

set_target_properties(SchachAnalyse PROPERTIES
  QT_ANDROID_PACKAGE_NAME ${APP_ID}
  QT_ANDROID_PACKAGE_SOURCE_DIR "${android_paket}"
  QT_ANDROID_APP_NAME "SchachAnalyse"
  QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
  QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
  QT_ANDROID_VERSION_CODE ${version_code}
  # Android 10: dafür ist das offizielle Stockfish gebaut.
  QT_ANDROID_MIN_SDK_VERSION 29
  # Neueste Fassung, die Qt 6.12 unterstützt. Ohne Angabe nähme Qt beim Übersetzen die
  # höchste installierte, auf den GitHub-Rechnern auch Betas.
  QT_ANDROID_TARGET_SDK_VERSION 37
  QT_ANDROID_COMPILE_SDK_VERSION 37.0
)
