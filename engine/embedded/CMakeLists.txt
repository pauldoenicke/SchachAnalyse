# SPDX-License-Identifier: GPL-3.0-or-later
# Stockfish from its unmodified source code as a library, without main.cpp. uci.cpp is needed
# because other parts use its conversions. Its loop never runs.

find_package(Threads REQUIRED)

set(stockfish_files
  attacks.cpp
  benchmark.cpp
  bitboard.cpp
  engine.cpp
  evaluate.cpp
  memory.cpp
  misc.cpp
  movegen.cpp
  movepick.cpp
  nnue/features/full_threats.cpp
  nnue/features/half_ka_v2_hm.cpp
  nnue/features/pp_3wide.cpp
  nnue/network.cpp
  nnue/nnue_accumulator.cpp
  nnue/nnue_misc.cpp
  position.cpp
  score.cpp
  search.cpp
  syzygy/tbprobe.cpp
  thread.cpp
  timeman.cpp
  tt.cpp
  tune.cpp
  uci.cpp
  ucioption.cpp
)
list(TRANSFORM stockfish_files PREPEND "${STOCKFISH_SOURCE}/src/")

add_library(StockfishLibrary STATIC ${stockfish_files})
set_target_properties(StockfishLibrary PROPERTIES AUTOMOC OFF)
target_include_directories(StockfishLibrary SYSTEM INTERFACE "${STOCKFISH_SOURCE}")
target_link_libraries(StockfishLibrary PUBLIC Threads::Threads)

# As in the Makefile of Stockfish. Without optimization it would be too slow even for tests.
target_compile_options(StockfishLibrary PRIVATE -O3 -funroll-loops)
target_compile_definitions(StockfishLibrary PUBLIC
  NDEBUG
  IS_64BIT
  # The network is a separate file. The app does not use tablebases, and their code often calls exit().
  NNUE_EMBEDDING_OFF
  NO_TABLEBASES
)
if(IOS)
  # Without the dotprod instructions: devices with A12 and older run iOS 18 but lack them.
  target_compile_definitions(StockfishLibrary PUBLIC USE_NEON=8 USE_POPCNT)
else()
  # Only for the tests on Linux. More instruction sets would also apply to the files of the app.
  target_compile_definitions(StockfishLibrary PUBLIC USE_SSE2)
endif()

target_sources(SchachAnalyseEngine PRIVATE
  embedded_engine.cpp
  embedded_engine.h
  stockfish_runner.cpp
  stockfish_runner.h
)
target_link_libraries(SchachAnalyseEngine PRIVATE StockfishLibrary)
