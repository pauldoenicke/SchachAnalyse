# SPDX-License-Identifier: GPL-3.0-or-later
# Chess logic without Qt, because the room server uses it too.

# When updating, change the commit in scripts/third_party_licenses.py as well and run that script.
set(CHESS_LIBRARY_COMMIT 19b1ba5988df79135383892bd9c5131a7d2ce7b8) # 0.9.13
set(CHESS_LIBRARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/chess-library")
file(DOWNLOAD
  "https://raw.githubusercontent.com/Disservin/chess-library/${CHESS_LIBRARY_COMMIT}/include/chess.hpp"
  "${CHESS_LIBRARY_DIR}/chess.hpp"
  EXPECTED_HASH SHA256=8fe32a50b9a4ceab155ed357230679067d9331867dc433b126631f3360b20a26
)

add_library(SchachCore STATIC
  game/game.cpp
  game/game.h
  game/result.h
  notation/clock.cpp
  notation/clock.h
  notation/fen.cpp
  notation/fen.h
  notation/pgn_reader.cpp
  notation/pgn_reader.h
  notation/pgn_tokenizer.cpp
  notation/pgn_tokenizer.h
  notation/pgn_writer.cpp
  notation/pgn_writer.h
  notation/san.cpp
  notation/san.h
  notation/uci.cpp
  notation/uci.h
  rules/ending.h
  rules/move.h
  rules/piece.h
  rules/position.cpp
  rules/position.h
  rules/square.h
)
set_target_properties(SchachCore PROPERTIES AUTOMOC OFF)
target_include_directories(SchachCore PUBLIC "${PROJECT_SOURCE_DIR}")
target_include_directories(SchachCore SYSTEM PRIVATE "${CHESS_LIBRARY_DIR}")
