# SPDX-License-Identifier: GPL-3.0-or-later
# Tests cmake/DownloadPinned.cmake with local files instead of a server. An error ends the whole script, so this one
# calls itself again for every download.
#   cmake -DFOLDER=<empty folder> -P tst_download_pinned.cmake
cmake_minimum_required(VERSION 3.25)

set(source "${FOLDER}/source.txt")
set(target "${FOLDER}/target/file.txt")
set(content "right content")
string(SHA256 checksum "${content}")

if(DOWNLOAD)
  include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/DownloadPinned.cmake")
  function(pause_before_download seconds)
    message(STATUS "Pause of ${seconds}")
    if(DOWNLOAD STREQUAL "available_later" AND seconds EQUAL 5)
      file(WRITE "${source}" "${content}")
    endif()
  endfunction()
  # On Windows the path starts with a drive instead of a slash.
  string(REGEX REPLACE "^/" "" path "${source}")
  download_pinned("file:///${path}" "${target}" "${checksum}")
  return()
endif()

function(prepare)
  file(REMOVE_RECURSE "${FOLDER}")
  file(MAKE_DIRECTORY "${FOLDER}")
endfunction()

# Sets "output". The expected pauses are a list.
function(download name succeeds pauses)
  execute_process(COMMAND "${CMAKE_COMMAND}" -DDOWNLOAD=${name} "-DFOLDER=${FOLDER}" -P "${CMAKE_SCRIPT_MODE_FILE}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
  if((result EQUAL 0 AND NOT succeeds) OR (NOT result EQUAL 0 AND succeeds))
    message(FATAL_ERROR "${name}: ended with ${result}\n${output}")
  endif()
  string(REGEX MATCHALL "Pause of [0-9]+" actual "${output}")
  list(TRANSFORM actual REPLACE "Pause of " "")
  if(NOT "${actual}" STREQUAL "${pauses}")
    message(FATAL_ERROR "${name}: pauses \"${actual}\" instead of \"${pauses}\"\n${output}")
  endif()
  file(GLOB rest "${target}.*")
  if(rest)
    message(FATAL_ERROR "${name}: the incomplete file is still there: ${rest}")
  endif()
  set(output "${output}" PARENT_SCOPE)
endfunction()

function(expect_target name expected)
  set(actual "")
  if(EXISTS "${target}")
    file(READ "${target}" actual)
  endif()
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "${name}: the file contains \"${actual}\" instead of \"${expected}\"")
  endif()
endfunction()

function(expect_output name)
  foreach(text IN LISTS ARGN)
    string(FIND "${output}" "${text}" position)
    if(position EQUAL -1)
      message(FATAL_ERROR "${name}: \"${text}\" is missing in the output\n${output}")
    endif()
  endforeach()
endfunction()

prepare()
file(WRITE "${source}" "${content}")
download(first_attempt TRUE "")
expect_target(first_attempt "${content}")

prepare()
download(available_later TRUE "2;5")
expect_target(available_later "${content}")

prepare()
download(never_available FALSE "2;5;15;40")
expect_target(never_available "")
expect_output(never_available "source.txt" "Reason: ")

prepare()
file(WRITE "${source}" "wrong content")
download(wrong_checksum FALSE "")
expect_target(wrong_checksum "")
expect_output(wrong_checksum "wrong checksum" "source.txt" "${checksum}")

# There is no source, so a download would fail.
prepare()
file(WRITE "${target}" "${content}")
download(already_there TRUE "")
expect_target(already_there "${content}")

prepare()
file(WRITE "${source}" "${content}")
file(WRITE "${target}" "outdated content")
download(outdated TRUE "")
expect_target(outdated "${content}")

# A folder with the name of the file, so that it cannot be renamed
prepare()
file(WRITE "${source}" "${content}")
file(WRITE "${target}/occupied" "")
download(cannot_be_renamed FALSE "")
expect_output(cannot_be_renamed "cannot be renamed" "file.txt")
