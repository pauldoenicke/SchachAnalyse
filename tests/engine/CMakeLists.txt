# SPDX-License-Identifier: GPL-3.0-or-later

add_executable(test_engine test_engine.cpp)

function(add_engine_test name)
  qt_add_executable(tst_${name} ${ARGN})
  target_link_libraries(tst_${name} PRIVATE SchachAnalyseEngine Qt6::Test)
  add_test(NAME engine.${name} COMMAND tst_${name})
  set_tests_properties(engine.${name} PROPERTIES TIMEOUT 120)
endfunction()

add_engine_test(position_check tst_position_check.cpp)
add_engine_test(uci_parser tst_uci_parser.cpp)
add_engine_test(uci_engine tst_uci_engine.cpp search_log.h)
target_compile_definitions(tst_uci_engine PRIVATE TEST_ENGINE="$<TARGET_FILE:test_engine>")
add_dependencies(tst_uci_engine test_engine)

# Tests the real Stockfish. With a command it runs as a process.
function(add_stockfish_test name source)
  add_engine_test(${name} tst_stockfish.cpp real_stockfish.h search_log.h ${source})
  list(TRANSFORM ARGN REPLACE "(.+)" "\"\\1\"")
  list(JOIN ARGN "," command)
  target_compile_definitions(tst_${name} PRIVATE
    STOCKFISH_VERSION="${STOCKFISH_VERSION}" "STOCKFISH_COMMAND=${command}")
  # QtTest would otherwise report skipped tests as passed.
  set_tests_properties(engine.${name} PROPERTIES SKIP_REGULAR_EXPRESSION "SKIP   : .*initTestCase")
endfunction()

if(BUNDLE_STOCKFISH)
  add_stockfish_test(stockfish_process stockfish_process.cpp "${STOCKFISH_PROGRAM}")
  # Runs next to the app, so the relative path is the same. On macOS that would be inside the
  # bundle, where the test must not end up.
  if(NOT APPLE)
    add_engine_test(create_engine tst_create_engine.cpp search_log.h)
    set_target_properties(tst_create_engine PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "$<TARGET_FILE_DIR:SchachAnalyse>")
  endif()
else()
  add_stockfish_test(stockfish_process stockfish_process.cpp)
endif()

if(STOCKFISH_NET_FILE)
  add_stockfish_test(stockfish_embedded stockfish_embedded.cpp)
  add_engine_test(embedded_engine tst_embedded_engine.cpp search_log.h)
  foreach(name stockfish_embedded embedded_engine)
    target_compile_definitions(tst_${name} PRIVATE STOCKFISH_NET_FILE="${STOCKFISH_NET_FILE}")
  endforeach()
endif()

if(BUNDLE_STOCKFISH AND STOCKFISH_WEB_TEST)
  find_program(NODE node REQUIRED)
  foreach(variant IN LISTS STOCKFISH_WEB_TEST)
    add_stockfish_test(stockfish_web_${variant} stockfish_process.cpp
      "${NODE}" "${STOCKFISH_WEB_FOLDER}/${variant}/stockfish.js")
  endforeach()
endif()

add_subdirectory(update)
