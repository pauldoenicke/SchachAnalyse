# SPDX-License-Identifier: GPL-3.0-or-later

# Als Bibliothek, damit die Tests dasselbe Fenster laden wie die App.
qt_add_library(SchachAnalyseUi STATIC)
qt_add_qml_module(SchachAnalyseUi
  URI SchachAnalyse
  QML_FILES
    qml/Main.qml
  SOURCES
    src/anwendung.cpp
    src/anwendung.h
)
target_compile_definitions(SchachAnalyseUi PRIVATE APP_VERSION="${PROJECT_VERSION}" APP_ID="${APP_ID}")
target_include_directories(SchachAnalyseUi PUBLIC src)
target_link_libraries(SchachAnalyseUi PUBLIC Qt6::Quick)

qt_add_executable(SchachAnalyse src/main.cpp)
target_link_libraries(SchachAnalyse PRIVATE SchachAnalyseUi SchachAnalyseUiplugin)

if(ANDROID)
  set(plattform android)
elseif(IOS)
  set(plattform ios)
elseif(EMSCRIPTEN)
  set(plattform web)
elseif(APPLE)
  set(plattform macos)
elseif(WIN32)
  set(plattform windows)
else()
  set(plattform linux)
endif()
include(Lizenztexte)
# Per include, denn Qt wertet die Eigenschaften der App am Ende dieses Ordners aus.
include("${PROJECT_SOURCE_DIR}/packaging/${plattform}/paket.cmake")
