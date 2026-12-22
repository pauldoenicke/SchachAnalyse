# SPDX-License-Identifier: GPL-3.0-or-later
qt_add_executable(tst_fenster tst_fenster.cpp)
target_compile_definitions(tst_fenster PRIVATE ERWARTETE_VERSION="${APP_VERSION}")
target_link_libraries(tst_fenster PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)

add_test(NAME app.fenster COMMAND tst_fenster)
# Software renderer, because the GitHub machines have no graphics card.
set_tests_properties(app.fenster PROPERTIES
  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
  TIMEOUT 60
)
