# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_executable(tst_stockfish_versions tst_stockfish_versions.cpp stockfish_setup.h)
target_link_libraries(tst_stockfish_versions PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
target_compile_definitions(tst_stockfish_versions PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
target_include_directories(tst_stockfish_versions PRIVATE ..)
add_dependencies(tst_stockfish_versions test_engine)
add_test(NAME app.stockfish.stockfish_versions COMMAND tst_stockfish_versions)
# Software renderer, because the GitHub machines have no graphics card.
set_tests_properties(app.stockfish.stockfish_versions PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 240)
needs_own_data_folder(app.stockfish.stockfish_versions)
