# SPDX-License-Identifier: GPL-3.0-or-later
# Downloads and verifies the official Stockfish for the target system. Afterwards these are set:
#   STOCKFISH_PROGRAM   executable (desktop, Android)
#   STOCKFISH_WEB_FOLDER one folder per variant for the browser, STOCKFISH_WEB_SIZE_<variant> in bytes
#   STOCKFISH_SOURCE    folder with the source code, STOCKFISH_NET_FILE its network (iOS, Linux)

option(BUNDLE_STOCKFISH "Download Stockfish and include it in the packages" ON)
set(STOCKFISH_WEB_TEST "" CACHE STRING
  "Browser variants of Stockfish to test with Node.js: lite, full or \"lite;full\"")
option(STOCKFISH_EMBEDDED_TEST "On Linux, also build and test Stockfish as a library, as on iOS" ON)
set(STOCKFISH_DOWNLOADS "${PROJECT_BINARY_DIR}/downloads" CACHE PATH
  "Folder for the downloaded archives, can be shared by several builds")

if(NOT BUNDLE_STOCKFISH)
  if(ANDROID OR IOS)
    message(FATAL_ERROR "Builds for Android and iOS always create a package, which needs Stockfish. "
      "Please build without -DBUNDLE_STOCKFISH=OFF.")
  endif()
  message(STATUS "Without Stockfish: the app has no engine, and packages cannot be built.")
  install(CODE "message(FATAL_ERROR \"No package without Stockfish. Please build with -DBUNDLE_STOCKFISH=ON.\")")
  return()
endif()

include(StockfishVersion)

# Downloads and extracts an archive. CMake aborts if the checksum is wrong.
function(stockfish_fetch url sha256 out_dir)
  get_filename_component(name "${url}" NAME)
  set(archive "${STOCKFISH_DOWNLOADS}/${name}")
  set(actual "")
  if(EXISTS "${archive}")
    file(SHA256 "${archive}" actual)
  endif()
  if(NOT actual STREQUAL sha256)
    file(DOWNLOAD "${url}" "${archive}" TLS_VERIFY ON INACTIVITY_TIMEOUT 60 STATUS status)
    file(SHA256 "${archive}" actual)
  endif()
  # EXPECTED_HASH would report a wrong checksum but continue with the script.
  if(NOT actual STREQUAL sha256)
    file(REMOVE "${archive}")
    message(FATAL_ERROR "${name} has the wrong checksum ${actual}.\nStatus: ${status}\nSource: ${url}")
  endif()

  # Checksum in the name, so nothing old remains after a version change.
  string(SUBSTRING ${sha256} 0 12 short)
  set(dir "${PROJECT_BINARY_DIR}/stockfish/${short}")
  if(NOT EXISTS "${dir}")
    file(REMOVE_RECURSE "${dir}.tmp")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${dir}.tmp")
    file(RENAME "${dir}.tmp" "${dir}")
  endif()
  set(${out_dir} "${dir}" PARENT_SCOPE)
endfunction()

if(EMSCRIPTEN OR STOCKFISH_WEB_TEST)
  stockfish_fetch("https://registry.npmjs.org/stockfish/-/stockfish-${STOCKFISH_WEB_VERSION}.tgz"
    ${STOCKFISH_WEB_SHA256} dir)
  set(STOCKFISH_WEB_FOLDER "${PROJECT_BINARY_DIR}/web/stockfish")
  set(file_lite lite-single)
  set(file_full single)
  foreach(variant lite full)
    set(STOCKFISH_WEB_SIZE_${variant} 0)
    foreach(suffix js wasm)
      # The script looks for the .wasm file under its own name.
      set(file "${STOCKFISH_WEB_FOLDER}/${variant}/stockfish.${suffix}")
      configure_file("${dir}/package/bin/stockfish-${STOCKFISH_VERSION}-${file_${variant}}.${suffix}"
        "${file}" COPYONLY)
      file(SIZE "${file}" size)
      math(EXPR STOCKFISH_WEB_SIZE_${variant} "${STOCKFISH_WEB_SIZE_${variant}} + ${size}")
    endforeach()
  endforeach()
endif()
if(EMSCRIPTEN)
  return()
endif()

set(suffix "")
set(type tar.gz)
if(ANDROID AND CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
  set(target android-arm64)
elseif(APPLE)
  # There is no file for iOS, but the one for macOS also contains source code and network.
  set(target macos)
elseif(WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
  set(target windows-x86-64)
  set(suffix .exe)
  set(type zip)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
  set(target linux-x86-64)
else()
  message(FATAL_ERROR "No Stockfish is configured for ${CMAKE_SYSTEM_NAME} on ${CMAKE_SYSTEM_PROCESSOR}. "
    "For development, -DBUNDLE_STOCKFISH=OFF builds without an engine.")
endif()
set(name stockfish-${target}-universal)
stockfish_fetch(
  "https://github.com/official-stockfish/Stockfish/releases/download/sf_${STOCKFISH_VERSION}/${name}.${type}"
  ${STOCKFISH_SHA256_${target}} dir)
set(official "${dir}/stockfish/${name}${suffix}")

# Same location relative to the app as later in the package.
set(STOCKFISH_PROGRAM "${PROJECT_BINARY_DIR}/libexec/schachanalyse/stockfish${suffix}")
get_filename_component(dir_of_program "${STOCKFISH_PROGRAM}" DIRECTORY)
file(MAKE_DIRECTORY "${dir_of_program}")
file(CREATE_LINK "${official}" "${STOCKFISH_PROGRAM}" COPY_ON_ERROR)

if(IOS OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND STOCKFISH_EMBEDDED_TEST))
  set(STOCKFISH_SOURCE "${dir}/stockfish")
  set(STOCKFISH_NET_FILE "${dir}/${STOCKFISH_NET}")
  if(NOT EXISTS "${STOCKFISH_NET_FILE}")
    # No release contains the network as a file, but the program exports its embedded one.
    execute_process(COMMAND "${official}" export_net "${STOCKFISH_NET_FILE}"
      OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
  endif()
  file(SHA256 "${STOCKFISH_NET_FILE}" sha256)
  if(NOT sha256 STREQUAL STOCKFISH_NET_SHA256)
    file(REMOVE "${STOCKFISH_NET_FILE}")
    message(FATAL_ERROR "The network ${STOCKFISH_NET} has the wrong checksum ${sha256}.")
  endif()
endif()
