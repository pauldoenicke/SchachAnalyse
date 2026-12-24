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

# Names of openings. When updating, change the commit in scripts/third_party_licenses.py as well.
set(OPENINGS_COMMIT 48a8c0e733facfdc9a3723fe882e51ec28014074) # 2026-11-20
set(OPENINGS_SHA256_a 3282e4c9155289a29224f9a85fba0decb46efa35c2fa5e39662d2ac48fb0f793)
set(OPENINGS_SHA256_b 2744a3890879bd9dce79093147fe5b6c3a9d9d42a3388af698e67b6829be1c48)
set(OPENINGS_SHA256_c 447bbd4b15d68067b150faf12bf66aa14b18582cf80d736aaa7c0081131806ef)
set(OPENINGS_SHA256_d 1cf4057a8aece94f27bb3f278ad410ee2844831a642364eeceaafa091dbcceda)
set(OPENINGS_SHA256_e 48c6f6645b031a5937c8386839debab0e2e48837251687ba1afb6369677f8546)
foreach(volume IN ITEMS a b c d e)
  set(file "${CMAKE_CURRENT_BINARY_DIR}/openings/${volume}.tsv")
  file(DOWNLOAD
    "https://raw.githubusercontent.com/lichess-org/chess-openings/${OPENINGS_COMMIT}/${volume}.tsv" "${file}"
    EXPECTED_HASH SHA256=${OPENINGS_SHA256_${volume}}
  )
  file(READ "${file}" OPENINGS_${volume})
endforeach()
configure_file(evaluation/opening_list.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/opening_list.cpp" @ONLY)

add_library(SchachCore STATIC
  "${CMAKE_CURRENT_BINARY_DIR}/opening_list.cpp"
  coach/activity.cpp
  coach/activity.h
  coach/attacks.cpp
  coach/attacks.h
  coach/castling_rights.cpp
  coach/castling_rights.h
  coach/consequences.cpp
  coach/consequences.h
  coach/drawbacks.cpp
  coach/drawbacks.h
  coach/effects.cpp
  coach/effects.h
  coach/endgame_king.cpp
  coach/endgame_king.h
  coach/exchanges.cpp
  coach/exchanges.h
  coach/explanation.cpp
  coach/explanation.h
  coach/game_summary.cpp
  coach/game_summary.h
  coach/king_play.cpp
  coach/king_play.h
  coach/loose_piece.cpp
  coach/loose_piece.h
  coach/material_gain.cpp
  coach/material_gain.h
  coach/mistake.cpp
  coach/mistake.h
  coach/pawns.cpp
  coach/pawns.h
  coach/plans.cpp
  coach/plans.h
  coach/played_line.cpp
  coach/played_line.h
  coach/reason.h
  coach/standing.cpp
  coach/standing.h
  coach/tactics.cpp
  coach/tactics.h
  coach/threats.cpp
  coach/threats.h
  evaluation/accuracy.cpp
  evaluation/accuracy.h
  evaluation/expected_points.cpp
  evaluation/expected_points.h
  evaluation/game_review.cpp
  evaluation/game_review.h
  evaluation/move_class.cpp
  evaluation/move_class.h
  evaluation/opening_book.cpp
  evaluation/opening_book.h
  evaluation/opening_list.h
  evaluation/sacrifice.cpp
  evaluation/sacrifice.h
  evaluation/score.h
  game/game.cpp
  game/game.h
  game/result.h
  notation/clock.cpp
  notation/clock.h
  notation/fen.cpp
  notation/fen.h
  notation/nag.h
  notation/pgn_comparison.cpp
  notation/pgn_comparison.h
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
  rules/mating_material.cpp
  rules/mating_material.h
  rules/move.h
  rules/piece.h
  rules/position.cpp
  rules/position.h
  rules/square.h
)
set_target_properties(SchachCore PROPERTIES AUTOMOC OFF)
target_include_directories(SchachCore PUBLIC "${PROJECT_SOURCE_DIR}")
target_include_directories(SchachCore SYSTEM PRIVATE "${CHESS_LIBRARY_DIR}")
