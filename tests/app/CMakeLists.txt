# SPDX-License-Identifier: GPL-3.0-or-later
foreach(name IN ITEMS appearance back board edges files incoming layout load menu moves old_name_takeover restart search themes unsaved unsaved_games window)
  set(test tst_${name})
  qt_add_executable(${test} ${test}.cpp app_window.h)
  target_link_libraries(${test} PRIVATE OwlMateUi OwlMateUiplugin Qt6::Test)
  add_test(NAME app.${name} COMMAND ${test})
  # Software renderer, because the GitHub machines have no graphics card.
  set_tests_properties(app.${name} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    TIMEOUT 60
  )
endforeach()
# Many windows, and even more
set_tests_properties(app.back app.files app.incoming app.restart app.search PROPERTIES TIMEOUT 180)
set_tests_properties(app.edges PROPERTIES TIMEOUT 400)
# Starts the program itself
target_compile_definitions(tst_files PRIVATE APP_PROGRAM="$<TARGET_FILE:OwlMate>")
add_dependencies(tst_files OwlMate)
# With the list of file types that Qt uses on Windows and macOS
add_test(NAME app.files_own_types COMMAND tst_files suitableThingsCanBeDropped otherThingsAreRefused)
set_tests_properties(app.files_own_types PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;XDG_DATA_DIRS=${CMAKE_CURRENT_SOURCE_DIR}/file-types;OWN_MIME_TYPES=1"
  TIMEOUT 60
)
# Rule D5
foreach(scale IN ITEMS 1.5 2)
  foreach(name IN ITEMS board layout window)
    add_test(NAME app.${name}_scale_${scale} COMMAND tst_${name})
    set_tests_properties(app.${name}_scale_${scale} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_SCALE_FACTOR=${scale}"
      TIMEOUT 60
    )
  endforeach()
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # A colon in the path of the temporary folder, as with the drives of Windows
  set(folder "${CMAKE_CURRENT_BINARY_DIR}/C:")
  file(MAKE_DIRECTORY "${folder}")
  add_test(NAME app.window_path_with_colon COMMAND tst_window version)
  set_tests_properties(app.window_path_with_colon PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;TMPDIR=${folder}"
    TIMEOUT 60
  )
endif()
# For a file that behaves like one on Android
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.12 REQUIRED COMPONENTS CorePrivate)
target_link_libraries(tst_load PRIVATE Qt6::CorePrivate)
target_compile_definitions(tst_window PRIVATE EXPECTED_VERSION="${APP_VERSION}")

# Pictures of the user interface for people, see docs/building.md. Not part of a normal build.
qt_add_executable(screenshots EXCLUDE_FROM_ALL screenshots.cpp analysis_screenshots.cpp analysis_screenshots.h
  coach_screenshots.cpp coach_screenshots.h desktop_screenshots.cpp desktop_screenshots.h dropped.h search_screenshots.cpp search_screenshots.h
  stockfish_screenshots.cpp stockfish_screenshots.h friend/friend_screenshots.cpp friend/friend_screenshots.h
  friend/presentation_screenshots.cpp friend/presentation_screenshots.h
  album.h app_window.h engine_program.h fake_chesscom.h)
target_link_libraries(screenshots PRIVATE OwlMateUi OwlMateUiplugin Qt6::Test)
target_compile_definitions(screenshots PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
target_include_directories(screenshots PRIVATE .)
add_dependencies(screenshots test_engine)
if(BUNDLE_STOCKFISH)
  target_compile_definitions(screenshots PRIVATE STOCKFISH_PROGRAM="${STOCKFISH_PROGRAM}")
endif()

add_subdirectory(analysis)
add_subdirectory(coach)
add_subdirectory(friend)
add_subdirectory(stockfish)
