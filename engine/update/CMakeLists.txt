# SPDX-License-Identifier: GPL-3.0-or-later
# Finds, downloads and installs newer versions of Stockfish. Only part of the desktop app.

include(DownloadPinned)

# When updating, change the version in scripts/third_party_licenses.py as well and run that script.
set(MINIZ_VERSION 3.1.2)
set(MINIZ_DIR "${CMAKE_CURRENT_BINARY_DIR}/miniz-${MINIZ_VERSION}")
download_pinned(
  "https://github.com/richgel999/miniz/releases/download/${MINIZ_VERSION}/miniz-${MINIZ_VERSION}.zip"
  "${MINIZ_DIR}.zip"
  f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a
)
if(NOT EXISTS "${MINIZ_DIR}/miniz.c")
  file(ARCHIVE_EXTRACT INPUT "${MINIZ_DIR}.zip" DESTINATION "${MINIZ_DIR}")
endif()

add_library(miniz STATIC "${MINIZ_DIR}/miniz.c")
# The project only enables C++, and miniz is written for both.
set_source_files_properties("${MINIZ_DIR}/miniz.c" PROPERTIES LANGUAGE CXX)
set_target_properties(miniz PROPERTIES AUTOMOC OFF)
target_compile_options(miniz PRIVATE -w)
target_include_directories(miniz SYSTEM PUBLIC "${MINIZ_DIR}")
# Only reading, and nothing that could be confused with the zlib that Qt uses
target_compile_definitions(miniz PUBLIC
  MINIZ_NO_DEFLATE_APIS MINIZ_NO_STDIO MINIZ_NO_TIME MINIZ_NO_ZLIB_COMPATIBLE_NAMES)

qt_add_library(SchachAnalyseEngineUpdate STATIC
  archive.cpp
  archive.h
  engine_trial.cpp
  engine_trial.h
  engine_updater.cpp
  engine_updater.h
  folder_removal.cpp
  folder_removal.h
  gzip_reader.cpp
  gzip_reader.h
  http_transfer.cpp
  http_transfer.h
  patient_rename.cpp
  patient_rename.h
  release.cpp
  release.h
  tar_archive.cpp
  tar_archive.h
  update_error.h
  update_settings.h
  verified_archive.cpp
  verified_archive.h
  zip_archive.cpp
  zip_archive.h
)
target_link_libraries(SchachAnalyseEngineUpdate PUBLIC SchachAnalyseEngine Qt6::Network PRIVATE miniz)
