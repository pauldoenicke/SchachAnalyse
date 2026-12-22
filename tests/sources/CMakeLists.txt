# SPDX-License-Identifier: GPL-3.0-or-later

function(sources_test name source)
  string(REPLACE "." "_" target "tst_sources_${name}")
  qt_add_executable(${target} ${source} ${ARGN})
  target_link_libraries(${target} PRIVATE SchachAnalyseSources Qt6::Test)
  add_test(NAME sources.${name} COMMAND ${target})
  set_tests_properties(sources.${name} PROPERTIES TIMEOUT 60)
endfunction()

sources_test(input.input input/tst_input.cpp)
sources_test(input.text_games input/tst_text_games.cpp)
sources_test(chesscom.archive_parser chesscom/tst_archive_parser.cpp fake_archive.h test_server.h)
sources_test(chesscom.http_client chesscom/tst_http_client.cpp test_server.h)
sources_test(chesscom.response_cache chesscom/tst_response_cache.cpp)
sources_test(search.game_search search/tst_game_search.cpp fake_archive.h test_server.h)
sources_test(game_source tst_game_source.cpp fake_archive.h test_server.h)
