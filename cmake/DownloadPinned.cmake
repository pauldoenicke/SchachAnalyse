# SPDX-License-Identifier: GPL-3.0-or-later
# Downloads a file with a known checksum. Servers sometimes refuse requests for a moment, for example because too many
# come from the same address, so a failed download is tried again.

# A function of its own, so that the test can replace it.
function(pause_before_download seconds)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep ${seconds})
endfunction()

# Nothing is downloaded if the file is already there with the right checksum. A wrong checksum is an error at once.
function(download_pinned url file sha256)
  if(NOT sha256 MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "No valid SHA-256 checksum for ${url}: \"${sha256}\"")
  endif()
  if(EXISTS "${file}" AND NOT IS_DIRECTORY "${file}")
    file(SHA256 "${file}" actual)
    if(actual STREQUAL sha256)
      return()
    endif()
  endif()

  # Only a complete and verified file gets the final name. Several builds can share the folder, so each has its own.
  string(RANDOM LENGTH 12 unique)
  set(part "${file}.${unique}.part")
  set(pauses 2 5 15 40) # Seconds before each further attempt
  while(TRUE)
    # Not EXPECTED_HASH, which reports a failed download as an error that cannot be handled.
    file(DOWNLOAD "${url}" "${part}" TLS_VERIFY ON INACTIVITY_TIMEOUT 60 STATUS status LOG log)
    list(POP_FRONT status code reason)
    if(code EQUAL 0)
      break()
    endif()
    file(REMOVE "${part}")
    string(REPLACE "\"" "" reason "${reason}")
    # For errors of the server, the reason does not contain which one it was.
    string(REGEX MATCHALL "HTTP/[0-9.]+ [0-9][0-9][0-9]" answers "${log}")
    if(answers)
      list(POP_BACK answers answer)
      string(APPEND reason ", ${answer}")
    endif()
    list(LENGTH pauses left)
    if(left EQUAL 0)
      message(FATAL_ERROR "The download failed several times.\nSource: ${url}\nReason: ${reason}")
    endif()
    list(POP_FRONT pauses pause)
    message(STATUS "Download failed, next attempt in ${pause} s: ${url} (${reason})")
    pause_before_download(${pause})
  endwhile()

  file(SHA256 "${part}" actual)
  if(NOT actual STREQUAL sha256)
    file(REMOVE "${part}")
    message(FATAL_ERROR "The downloaded file has the wrong checksum.\nSource: ${url}\n"
      "Expected: ${sha256}\nReceived: ${actual}")
  endif()
  file(RENAME "${part}" "${file}" RESULT result)
  if(NOT result EQUAL 0)
    file(REMOVE "${part}")
    message(FATAL_ERROR "The downloaded file cannot be renamed.\nFile: ${file}\nReason: ${result}")
  endif()
endfunction()
