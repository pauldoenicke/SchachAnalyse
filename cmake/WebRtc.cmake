# SPDX-License-Identifier: GPL-3.0-or-later
# Downloads, verifies and configures libdatachannel with everything it needs, unchanged and as static libraries.
#   LibDataChannel::LibDataChannelStatic   WebRTC data channels, without media and WebSockets
#   MbedTLS::MbedTLS                       encryption for them, the same library on every system
#
# When updating, change scripts/third_party_licenses.py as well and run that script. The commits of usrsctp, libjuice
# and plog are those that libdatachannel names under deps/.
include(DownloadPinned)

set(LIBDATACHANNEL_VERSION 0.25.0)
set(MBEDTLS_VERSION 4.1.2) # long-term support until March 2029

set(WEBRTC_DOWNLOADS "${PROJECT_BINARY_DIR}/downloads" CACHE PATH
  "Folder for the downloaded archives of WebRTC, can be shared by several builds")

# Only used here, because the archives have to end up inside each other.
function(webrtc_fetch url name sha256 folder)
  set(archive "${WEBRTC_DOWNLOADS}/${name}")
  download_pinned("${url}" "${archive}" ${sha256})
  # Every archive contains one folder, whose name we do not want to depend on.
  file(REMOVE_RECURSE "${folder}" "${folder}.tmp")
  file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${folder}.tmp" PATTERNS ${ARGN})
  file(GLOB content "${folder}.tmp/*")
  file(RENAME "${content}" "${folder}")
  file(REMOVE_RECURSE "${folder}.tmp")
endfunction()

set(webrtc_dir "${PROJECT_BINARY_DIR}/webrtc/${LIBDATACHANNEL_VERSION}-${MBEDTLS_VERSION}")
if(NOT EXISTS "${webrtc_dir}/complete")
  set(github "https://github.com")
  webrtc_fetch(
    "${github}/paullouisageneau/libdatachannel/archive/refs/tags/v${LIBDATACHANNEL_VERSION}.tar.gz"
    libdatachannel-${LIBDATACHANNEL_VERSION}.tar.gz
    319a49bce81255bbac4ee28d1e3a8e12b1466030705319de4a4ed566541dc34a
    "${webrtc_dir}/libdatachannel"
    # The rest are examples and tests.
    "*/CMakeLists.txt" "*/LICENSE" "*/cmake/*" "*/include/*" "*/src/*")
  webrtc_fetch(
    "${github}/paullouisageneau/libjuice/archive/9924b454794e00237192c799b7d07d9c7b00af2e.tar.gz"
    libjuice-1.7.6.tar.gz
    fae77ffe265e7d0634d70b19fe4d1b19de7268a2f89b48691a49768095f00338
    "${webrtc_dir}/libdatachannel/deps/libjuice")
  webrtc_fetch(
    "${github}/sctplab/usrsctp/archive/6a768c4618ca2442cfda21064075f84ff94c1863.tar.gz"
    usrsctp-6a768c46.tar.gz
    ffa7076ee8b93d10a7048af9a45be38bf45f3b05cecfa4334c087120898be1ed
    "${webrtc_dir}/libdatachannel/deps/usrsctp")
  webrtc_fetch(
    "${github}/SergiusTheBest/plog/archive/94899e0b926ac1b0f4750bfbd495167b4a6ae9ef.tar.gz"
    plog-94899e0b.tar.gz
    92a08bce559b5f28aa88d3fd9071567414b9f43a83fe2a05a6dd14f1da536072
    "${webrtc_dir}/libdatachannel/deps/plog")
  webrtc_fetch(
    "${github}/Mbed-TLS/mbedtls/releases/download/mbedtls-${MBEDTLS_VERSION}/mbedtls-${MBEDTLS_VERSION}.tar.bz2"
    mbedtls-${MBEDTLS_VERSION}.tar.bz2
    392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126
    "${webrtc_dir}/mbedtls")
  file(TOUCH "${webrtc_dir}/complete")
endif()

enable_language(C)
block()
  foreach(tool MOC RCC UIC)
    set(CMAKE_AUTO${tool} OFF)
  endforeach()
  # The options of the libraries are set with normal variables.
  set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
  set(CMAKE_POLICY_DEFAULT_CMP0126 NEW)
  set(CMAKE_MESSAGE_LOG_LEVEL WARNING)
  set(CMAKE_POLICY_VERSION_MINIMUM 3.10) # Otherwise newer versions of CMake warn about old files.
  add_compile_options(-w)
  set(BUILD_SHARED_LIBS OFF)

  set(TF_PSA_CRYPTO_USER_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/mbedtls/crypto_config.h")
  set(MBEDTLS_USER_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/mbedtls/tls_config.h")
  set(ENABLE_PROGRAMS OFF)
  set(ENABLE_TESTING OFF)
  set(MBEDTLS_FATAL_WARNINGS OFF)
  set(TF_PSA_CRYPTO_FATAL_WARNINGS OFF)
  add_subdirectory("${webrtc_dir}/mbedtls" "${webrtc_dir}/build/mbedtls" EXCLUDE_FROM_ALL SYSTEM)
  # The name that libdatachannel looks for
  add_library(MbedTLS::MbedTLS INTERFACE IMPORTED GLOBAL)
  target_link_libraries(MbedTLS::MbedTLS INTERFACE MbedTLS::mbedtls MbedTLS::mbedx509)

  set(USE_MBEDTLS ON)
  set(NO_MEDIA ON)
  set(NO_WEBSOCKET ON)
  set(NO_EXAMPLES ON)
  set(NO_TESTS ON)
  set(NO_SERVER ON) # of libjuice
  add_subdirectory("${webrtc_dir}/libdatachannel" "${webrtc_dir}/build/libdatachannel" EXCLUDE_FROM_ALL SYSTEM)
  if(WIN32)
    # libdatachannel switches off the macros min and max of Windows for everything below it, but usrsctp needs them.
    target_compile_options(usrsctp PRIVATE -UNOMINMAX)
  endif()
endblock()
