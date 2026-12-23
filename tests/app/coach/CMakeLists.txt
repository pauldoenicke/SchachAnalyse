# SPDX-License-Identifier: GPL-3.0-or-later

foreach(name IN ITEMS coach explanation_text reason_text)
  qt_add_executable(tst_${name} tst_${name}.cpp)
  target_link_libraries(tst_${name} PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
  target_compile_definitions(tst_${name} PRIVATE ANALYZED_GAMES="${PROJECT_SOURCE_DIR}/tests/core/coach/games")
  add_test(NAME app.coach.${name} COMMAND tst_${name})
  set_tests_properties(app.coach.${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)
endforeach()
