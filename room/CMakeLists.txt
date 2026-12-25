# SPDX-License-Identifier: GPL-3.0-or-later
# Rooms without network and user interface, so that the host can run in a server as well.

qt_add_library(SchachAnalyseRoom STATIC
  access/nickname.cpp
  access/nickname.h
  access/secret.cpp
  access/secret.h
  connection/connection.cpp
  connection/connection.h
  fairplay/app_status.h
  fairplay/game_digest.cpp
  fairplay/game_digest.h
  fairplay/referee.cpp
  fairplay/referee.h
  fairplay/witness.cpp
  fairplay/witness.h
  host/room_host.cpp
  host/room_host.h
  host/room_terms.h
  participant/access.h
  participant/followed_game.cpp
  participant/followed_game.h
  participant/participant.cpp
  participant/participant.h
  participant/room_problem.h
  presentation/followed_presentation.cpp
  presentation/followed_presentation.h
  presentation/presentation_rules.cpp
  presentation/presentation_rules.h
  presentation/presentation_state.h
  presentation/presented_game.cpp
  presentation/presented_game.h
  presentation/shared_evaluation.cpp
  presentation/shared_evaluation.h
  presentation/shared_view.cpp
  presentation/shared_view.h
  protocol/fields.cpp
  protocol/fields.h
  protocol/json_format.cpp
  protocol/json_format.h
  protocol/message.h
  protocol/timing.h
  rules/chess_clock.cpp
  rules/chess_clock.h
  rules/game_end.cpp
  rules/game_end.h
  rules/live_game.cpp
  rules/live_game.h
  rules/time_control.h
  time/system_time.cpp
  time/system_time.h
  time/time_source.h
)
target_include_directories(SchachAnalyseRoom PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(SchachAnalyseRoom PUBLIC SchachCore Qt6::Core)
