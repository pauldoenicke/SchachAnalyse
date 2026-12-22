# SPDX-License-Identifier: GPL-3.0-or-later
qt_add_executable(tst_window tst_window.cpp)
target_compile_definitions(tst_window PRIVATE EXPECTED_VERSION="${APP_VERSION}")
target_link_libraries(tst_window PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)

add_test(NAME app.window COMMAND tst_window)
# Software renderer, because the GitHub machines have no graphics card.
set_tests_properties(app.window PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
  TIMEOUT 60
)
