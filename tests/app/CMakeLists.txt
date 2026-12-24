# SPDX-License-Identifier: GPL-3.0-or-later
foreach(name IN ITEMS appearance board files layout load menu moves search themes unsaved window)
  set(test tst_${name})
  qt_add_executable(${test} ${test}.cpp app_window.h)
  target_link_libraries(${test} PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
  add_test(NAME app.${name} COMMAND ${test})
  # Software renderer, because the GitHub machines have no graphics card.
  set_tests_properties(app.${name} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    TIMEOUT 60
  )
endforeach()
# Many windows
set_tests_properties(app.files app.search PROPERTIES TIMEOUT 180)
# Starts the program itself
target_compile_definitions(tst_files PRIVATE APP_PROGRAM="$<TARGET_FILE:SchachAnalyse>")
add_dependencies(tst_files SchachAnalyse)
# For a file that behaves like one on Android
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.12 REQUIRED COMPONENTS CorePrivate)
target_link_libraries(tst_load PRIVATE Qt6::CorePrivate)
target_compile_definitions(tst_window PRIVATE EXPECTED_VERSION="${APP_VERSION}")

# Pictures of the user interface for people, see docs/building.md. Not part of a normal build.
qt_add_executable(screenshots EXCLUDE_FROM_ALL screenshots.cpp analysis_screenshots.cpp analysis_screenshots.h
  coach_screenshots.cpp coach_screenshots.h desktop_screenshots.cpp desktop_screenshots.h dropped.h search_screenshots.cpp search_screenshots.h
  stockfish_screenshots.cpp stockfish_screenshots.h album.h app_window.h engine_program.h fake_chesscom.h)
target_link_libraries(screenshots PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
target_compile_definitions(screenshots PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
target_include_directories(screenshots PRIVATE .)
add_dependencies(screenshots test_engine)
if(BUNDLE_STOCKFISH)
  target_compile_definitions(screenshots PRIVATE STOCKFISH_PROGRAM="${STOCKFISH_PROGRAM}")
endif()

add_subdirectory(analysis)
add_subdirectory(coach)
add_subdirectory(stockfish)
