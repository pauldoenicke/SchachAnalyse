# SPDX-License-Identifier: GPL-3.0-or-later

foreach(name IN ITEMS coach explanation_text reason_text)
  qt_add_executable(tst_${name} tst_${name}.cpp)
  target_link_libraries(tst_${name} PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
  target_compile_definitions(tst_${name} PRIVATE ANALYZED_GAMES="${PROJECT_SOURCE_DIR}/tests/core/coach/games")
  add_test(NAME app.coach.${name} COMMAND tst_${name})
  set_tests_properties(app.coach.${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endforeach()

qt_add_executable(tst_coach_view tst_coach_view.cpp engine_script.h ../app_window.h ../engine_program.h)
target_link_libraries(tst_coach_view PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
target_compile_definitions(tst_coach_view PRIVATE ANALYZED_GAMES="${PROJECT_SOURCE_DIR}/tests/core/coach/games" TEST_ENGINE="$<TARGET_FILE:test_engine>")
target_include_directories(tst_coach_view PRIVATE ..)
add_dependencies(tst_coach_view test_engine)
add_test(NAME app.coach.coach_view COMMAND tst_coach_view)
# Software renderer, because the GitHub machines have no graphics card.
set_tests_properties(app.coach.coach_view PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 180)
