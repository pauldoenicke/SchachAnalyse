# SPDX-License-Identifier: GPL-3.0-or-later

function(analysis_test name)
  qt_add_executable(tst_${name} tst_${name}.cpp ${ARGN})
  target_link_libraries(tst_${name} PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
  add_test(NAME app.analysis.${name} COMMAND tst_${name})
  set_tests_properties(app.analysis.${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 120)
endfunction()

analysis_test(analysis_cache)
analysis_test(game_analysis analysis_setup.h)
target_compile_definitions(tst_game_analysis PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
add_dependencies(tst_game_analysis test_engine)

if(BUNDLE_STOCKFISH)
  analysis_test(opera_game analysis_setup.h)
  target_compile_definitions(tst_opera_game PRIVATE STOCKFISH_PROGRAM="${STOCKFISH_PROGRAM}")
endif()
