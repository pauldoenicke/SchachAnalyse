# SPDX-License-Identifier: GPL-3.0-or-later
foreach(name IN ITEMS friend_connection friend_game friend_lock friend_questions friend_saving friend_text friend_view presentation)
  set(test tst_${name})
  qt_add_executable(${test} ${test}.cpp friend_window.h link_network.h memory_rooms.h ../app_window.h)
  target_include_directories(${test} PRIVATE ..)
  target_link_libraries(${test} PRIVATE SchachAnalyseUi SchachAnalyseUiplugin Qt6::Test)
  target_compile_definitions(${test} PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
  add_dependencies(${test} test_engine)
  add_test(NAME app.${name} COMMAND ${test})
  set_tests_properties(app.${name} PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    TIMEOUT 300
  )
endforeach()
# friend_text only reads and writes settings.
needs_own_data_folder(app.friend_connection app.friend_game app.friend_lock app.friend_questions app.friend_saving
  app.friend_view app.presentation)
