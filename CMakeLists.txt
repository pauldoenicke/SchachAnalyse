# SPDX-License-Identifier: GPL-3.0-or-later
# 3.25 verlangt Qt 6.12. Das AppImage braucht CPack ab 4.2.
cmake_minimum_required(VERSION 3.25)

set(APP_VERSION "0.0.0" CACHE STRING "Version der App, setzt der Release-Workflow")
project(SchachAnalyse VERSION ${APP_VERSION} LANGUAGES CXX)
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

# Nach dem ersten Release nicht mehr ändern, sonst gilt die App als eine andere.
set(APP_ID io.github.pauldoenicke.schachanalyse)

include(Compiler)

find_package(Qt6 6.12 REQUIRED COMPONENTS Quick)
qt_standard_project_setup(REQUIRES 6.12)
# Das QML-Modul heißt wie die App. Im selben Ordner käme es dem Programm in die Quere.
set(QT_QML_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/qml")

add_subdirectory(app)
if(NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  add_subdirectory(tests)
endif()
