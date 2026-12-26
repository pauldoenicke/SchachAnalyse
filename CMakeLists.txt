# SPDX-License-Identifier: GPL-3.0-or-later
# Qt 6.12 requires 3.25. The AppImage needs CPack 4.2 or newer.
cmake_minimum_required(VERSION 3.25)

set(APP_VERSION "0.0.0" CACHE STRING "Version of the app, set by the release workflow")
project(OwlMate VERSION ${APP_VERSION} LANGUAGES CXX)
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

# Do not change after the first release, otherwise systems treat it as a different app.
set(APP_ID io.github.pauldoenicke.owlmate)
if(APPLE AND NOT IOS)
  # Qt stores the settings under the reversed domain and the name of the application, macOS its own under the bundle
  # identifier. If they differed only in case, both would write to the same file without knowing of each other.
  set(APP_ID io.github.pauldoenicke.OwlMate)
endif()

include(Compiler)
include(Stockfish)

# Whether the user can add newer versions of Stockfish. Phones and browsers only run what is part of the app.
if(NOT (ANDROID OR IOS OR EMSCRIPTEN))
  set(ENGINE_UPDATES ON)
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS Network Quick QuickControls2 Svg)
if(WIN32)
  # Qt puts all programs into one folder there. The app looks for Stockfish relative to its own folder, so it has to be
  # one below the build folder, as in the package. By default it would be the build folder itself.
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
endif()
qt_standard_project_setup(REQUIRES 6.12)
# The QML module has the same name as the app. In the same folder it would clash with the binary.
set(QT_QML_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/qml")

add_subdirectory(core)
add_subdirectory(engine)
add_subdirectory(sources)
add_subdirectory(room)
add_subdirectory(connections)
add_subdirectory(app)
target_link_libraries(OwlMate PRIVATE OwlMateEngine)
if(NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  add_subdirectory(tests)
endif()
