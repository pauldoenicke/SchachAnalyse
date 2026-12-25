# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Qt6 6.12 REQUIRED COMPONENTS Test)
# Only for the test code itself. Optimizing it takes longer than running it.
add_compile_options(-O0)

add_subdirectory(cmake)
add_subdirectory(core)
add_subdirectory(app)
add_subdirectory(engine)
add_subdirectory(sources)
add_subdirectory(room)
add_subdirectory(connections)
