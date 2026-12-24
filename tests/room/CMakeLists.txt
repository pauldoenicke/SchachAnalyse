# SPDX-License-Identifier: GPL-3.0-or-later

function(room_test name source)
  string(REPLACE "." "_" target "tst_room_${name}")
  qt_add_executable(${target} ${source} ${ARGN})
  target_link_libraries(${target} PRIVATE SchachAnalyseRoom Qt6::Test)
  add_test(NAME room.${name} COMMAND ${target})
  set_tests_properties(room.${name} PROPERTIES TIMEOUT 60)
endfunction()

set(simulation memory_connection.h room_setup.h simulated_time.h)

room_test(access access/tst_access.cpp)
room_test(discarding connection/tst_discarding.cpp ${simulation})
room_test(system_time time/tst_system_time.cpp)
room_test(live_game rules/tst_live_game.cpp)
room_test(json_format protocol/tst_json_format.cpp)
room_test(joining host/tst_joining.cpp ${simulation})
room_test(playing tst_playing.cpp ${simulation})
room_test(interruptions tst_interruptions.cpp ${simulation})
room_test(dishonest_host participant/tst_dishonest_host.cpp ${simulation})
room_test(fair_play fairplay/tst_fair_play.cpp ${simulation})
room_test(random tst_random.cpp ${simulation})
room_test(random_rooms tst_random_rooms.cpp ${simulation})
