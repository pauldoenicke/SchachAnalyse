# SPDX-License-Identifier: GPL-3.0-or-later

qt_add_library(OwlMateEngine STATIC
  analysis.h
  analysis_collector.cpp
  analysis_collector.h
  create_engine.h
  engine.cpp
  engine.h
  engine_variant.cpp
  engine_variant.h
  position_check.cpp
  position_check.h
  search_line.h
  uci/uci_parser.cpp
  uci/uci_parser.h
)
target_include_directories(OwlMateEngine PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(OwlMateEngine PUBLIC Qt6::Core)
# Changing BUNDLE_STOCKFISH adds sources, but CMake does not run moc again for that in an existing build folder.
file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/OwlMateEngine_autogen/timestamp")

if(IOS)
  target_sources(OwlMateEngine PRIVATE embedded/create_engine.cpp)
  target_compile_definitions(OwlMateEngine PRIVATE STOCKFISH_NET="${STOCKFISH_NET}")
else()
  target_sources(OwlMateEngine PRIVATE
    uci/uci_channel.h
    uci/uci_engine.cpp
    uci/uci_engine.h
  )
  if(EMSCRIPTEN)
    target_sources(OwlMateEngine PRIVATE
      web/create_engine.cpp
      web/worker_channel.cpp
      web/worker_channel.h
    )
    target_compile_definitions(OwlMateEngine PRIVATE
      STOCKFISH_LITE_SIZE=${STOCKFISH_WEB_SIZE_lite} STOCKFISH_FULL_SIZE=${STOCKFISH_WEB_SIZE_full})
  else()
    target_sources(OwlMateEngine PRIVATE
      uci/create_engine.cpp
      uci/line_splitter.cpp
      uci/line_splitter.h
      uci/memory_pages.cpp
      uci/memory_pages.h
      uci/process_channel.cpp
      uci/process_channel.h
      uci/stockfish_path.cpp
      uci/stockfish_path.h
    )
    # Relative to the folder of the app.
    if(APPLE)
      set(stockfish_path ../Resources/stockfish)
    else()
      set(stockfish_path ../libexec/owlmate/stockfish${CMAKE_EXECUTABLE_SUFFIX})
    endif()
    include(StockfishVersion)
    target_compile_definitions(OwlMateEngine PRIVATE
      STOCKFISH_PATH="${stockfish_path}" STOCKFISH_VERSION="${STOCKFISH_VERSION}")
    if(ENGINE_UPDATES)
      target_sources(OwlMateEngine PRIVATE uci/installed_engines.cpp uci/installed_engines.h)
      target_compile_definitions(OwlMateEngine PRIVATE ENGINE_UPDATES)
      add_subdirectory(update)
    endif()
  endif()
endif()

# On Linux only for the tests, so that errors do not first show up on an iPhone.
if(STOCKFISH_NET_FILE)
  add_subdirectory(embedded)
endif()
