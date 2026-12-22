# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_library(SchachAnalyseSources STATIC
  chesscom/archive_month.h
  chesscom/archive_parser.cpp
  chesscom/archive_parser.h
  chesscom/chesscom_api.cpp
  chesscom/chesscom_api.h
  chesscom/game_finder.cpp
  chesscom/game_finder.h
  chesscom/game_info_parser.cpp
  chesscom/game_info_parser.h
  chesscom/http_client.cpp
  chesscom/http_client.h
  chesscom/response_cache.cpp
  chesscom/response_cache.h
  game_source.cpp
  game_source.h
  game_summary.h
  input/chesscom_link.cpp
  input/chesscom_link.h
  input/input.cpp
  input/input.h
  input/text_games.cpp
  input/text_games.h
  input/username.cpp
  input/username.h
  loaded_game.h
  search/game_filter.cpp
  search/game_filter.h
  search/game_search.cpp
  search/game_search.h
  source_error.h
)
target_include_directories(SchachAnalyseSources PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(SchachAnalyseSources PUBLIC SchachCore Qt6::Core Qt6::Network)
