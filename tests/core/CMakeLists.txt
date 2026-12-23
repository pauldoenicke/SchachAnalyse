# SPDX-License-Identifier: GPL-3.0-or-later

function(core_test name source)
  string(REPLACE "." "_" target "tst_core_${name}")
  qt_add_executable(${target} ${source} ${ARGN})
  target_link_libraries(${target} PRIVATE SchachCore Qt6::Test)
  add_test(NAME core.${name} COMMAND ${target})
  # If reading hangs on broken data, the test should fail instead of waiting.
  set_tests_properties(core.${name} PROPERTIES TIMEOUT 120)
endfunction()

core_test(rules.perft rules/tst_perft.cpp)
core_test(rules.position rules/tst_position.cpp)
core_test(notation.fen notation/tst_fen.cpp)
core_test(notation.uci notation/tst_uci.cpp)
core_test(notation.san notation/tst_san.cpp)
core_test(notation.pgn notation/tst_pgn.cpp)
core_test(notation.pgn_damaged notation/tst_pgn_damaged.cpp)
core_test(notation.random notation/tst_random.cpp)
core_test(game.game game/tst_game.cpp)
core_test(evaluation.accuracy evaluation/tst_accuracy.cpp)
core_test(evaluation.sacrifice evaluation/tst_sacrifice.cpp)
core_test(evaluation.opening_book evaluation/tst_opening_book.cpp)
core_test(evaluation.move_class evaluation/tst_move_class.cpp evaluation/known_moves.h)
