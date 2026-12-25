# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12 REQUIRED COMPONENTS Test)
# Only for the test code itself. Optimizing it takes longer than running it.
add_compile_options(-O0)

if(WIN32)
  # Without a console, QtTest writes to the debugger there, and CTest has nothing to show when a test fails. CTest
  # includes this file before it starts the tests, which inherit the variable.
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/visible-output.cmake" "set(ENV{QT_FORCE_STDERR_LOGGING} 1)\n")
  set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${CMAKE_CURRENT_BINARY_DIR}/visible-output.cmake")
endif()

# Tests that cannot run on every system are still built there, and CTest lists them as disabled.

# For tests with two players on one computer, who need a folder each for the data of the app. They set XDG_DATA_HOME,
# which Qt ignores on Windows and macOS, so both would share one folder.
function(needs_own_data_folder)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set_tests_properties(${ARGN} PROPERTIES DISABLED TRUE)
  endif()
endfunction()

# For tests whose versions of Stockfish are shell scripts
function(needs_shell_scripts)
  if(WIN32)
    set_tests_properties(${ARGN} PROPERTIES DISABLED TRUE)
  endif()
endfunction()

add_subdirectory(cmake)
add_subdirectory(core)
add_subdirectory(app)
add_subdirectory(engine)
add_subdirectory(sources)
add_subdirectory(room)
add_subdirectory(connections)
add_subdirectory(packaging)
