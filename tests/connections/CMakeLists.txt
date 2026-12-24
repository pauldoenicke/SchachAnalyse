# SPDX-License-Identifier: GPL-3.0-or-later

function(connections_test name source)
  set(target "tst_connections_${name}")
  qt_add_executable(${target} ${source} ${ARGN})
  target_link_libraries(${target} PRIVATE SchachAnalyseConnections Qt6::Test)
  add_test(NAME connections.${name} COMMAND ${target})
  set_tests_properties(connections.${name} PROPERTIES TIMEOUT 120)
endfunction()

connections_test(data data/tst_connection_data.cpp example_data.h)
connections_test(text exchange/tst_text.cpp example_data.h)
connections_test(text_exchange exchange/tst_text_exchange.cpp example_data.h)
connections_test(message_chunks pairing/tst_message_chunks.cpp)
connections_test(pairing pairing/tst_pairing.cpp direct_exchange.h)
connections_test(session_description webrtc/tst_session_description.cpp example_data.h)
connections_test(link webrtc/tst_link.cpp)
connections_test(room webrtc/tst_room.cpp direct_exchange.h)
connections_test(local local/tst_local_connection.cpp)
