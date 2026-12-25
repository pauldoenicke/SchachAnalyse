# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12 REQUIRED COMPONENTS Test)
# Only for the test code itself. Optimizing it takes longer than running it.
add_compile_options(-O0)

# For tests that need folders of their own for the data of the app, for example one for each of two players, or that
# delete everything in there. They set XDG_DATA_HOME, which Qt only follows on Linux. Windows and macOS would use the
# real folder of the user, so the tests are built there, but CTest lists them as disabled.
function(needs_own_data_folder)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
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
