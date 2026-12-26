# SPDX-License-Identifier: GPL-3.0-or-later

function(analysis_test name)
  qt_add_executable(tst_${name} tst_${name}.cpp ${ARGN})
  target_link_libraries(tst_${name} PRIVATE OwlMateUi OwlMateUiplugin Qt6::Test)
  add_test(NAME app.analysis.${name} COMMAND tst_${name})
  set_tests_properties(app.analysis.${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
endfunction()

analysis_test(analysis_cache)
analysis_test(game_analysis analysis_setup.h own_settings.h)
target_compile_definitions(tst_game_analysis PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
add_dependencies(tst_game_analysis test_engine)

analysis_test(several_engines analysis_setup.h child_processes.h own_settings.h)
target_compile_definitions(tst_several_engines PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
add_dependencies(tst_several_engines test_engine)

analysis_test(analysis_view ../app_window.h ../engine_program.h)
target_compile_definitions(tst_analysis_view PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
target_include_directories(tst_analysis_view PRIVATE ..)
add_dependencies(tst_analysis_view test_engine)
# Software renderer, because the GitHub machines have no graphics card.
set_tests_properties(app.analysis.analysis_view PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

if(BUNDLE_STOCKFISH)
  analysis_test(opera_game analysis_setup.h own_settings.h)
  analysis_test(stable_results analysis_setup.h own_settings.h)
  foreach(name opera_game stable_results)
    target_compile_definitions(tst_${name} PRIVATE STOCKFISH_PROGRAM="${STOCKFISH_PROGRAM}")
  endforeach()
endif()
