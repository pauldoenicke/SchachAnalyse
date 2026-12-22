# SPDX-License-Identifier: GPL-3.0-or-later

# A library, so that the tests load the same window as the app.
qt_add_library(SchachAnalyseUi STATIC)
qt_add_qml_module(SchachAnalyseUi
  URI SchachAnalyse
  QML_FILES
    qml/Main.qml
  SOURCES
    src/application.cpp
    src/application.h
)
target_compile_definitions(SchachAnalyseUi PRIVATE APP_VERSION="${PROJECT_VERSION}" APP_ID="${APP_ID}")
target_include_directories(SchachAnalyseUi PUBLIC src)
target_link_libraries(SchachAnalyseUi PUBLIC Qt6::Quick)

qt_add_executable(SchachAnalyse src/main.cpp)
target_link_libraries(SchachAnalyse PRIVATE SchachAnalyseUi SchachAnalyseUiplugin)

if(ANDROID)
  set(platform android)
elseif(IOS)
  set(platform ios)
elseif(EMSCRIPTEN)
  set(platform web)
elseif(APPLE)
  set(platform macos)
elseif(WIN32)
  set(platform windows)
else()
  set(platform linux)
endif()
include(LicenseTexts)
# Via include, because Qt evaluates the app's properties at the end of this folder.
include("${PROJECT_SOURCE_DIR}/packaging/${platform}/package.cmake")
