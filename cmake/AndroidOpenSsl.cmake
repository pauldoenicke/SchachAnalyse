# SPDX-License-Identifier: GPL-3.0-or-later
# Builds OpenSSL for Android. Qt needs it for https, but its Android packages do not contain it. Ready-made
# binaries exist, but only of versions that no longer get security fixes.
#   ANDROID_OPENSSL_LIBRARIES  both libraries, the target AndroidOpenSsl builds them

# Long-term support until April 2030. When updating, change scripts/third_party_licenses.py as well.
set(openssl_version 3.5.10)
set(openssl_sha256 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03)

if(NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "OpenSSL is only configured for arm64-v8a, not for ${CMAKE_ANDROID_ARCH_ABI}.")
endif()
find_program(PERL perl REQUIRED)
find_program(MAKE make REQUIRED)
cmake_host_system_information(RESULT openssl_jobs QUERY NUMBER_OF_LOGICAL_CORES)

set(openssl_dir "${PROJECT_BINARY_DIR}/openssl-${openssl_version}")
if(NOT EXISTS "${openssl_dir}/Configure")
  set(archive "${PROJECT_BINARY_DIR}/downloads/openssl-${openssl_version}.tar.gz")
  file(DOWNLOAD
    "https://github.com/openssl/openssl/releases/download/openssl-${openssl_version}/openssl-${openssl_version}.tar.gz"
    "${archive}" EXPECTED_HASH SHA256=${openssl_sha256} TLS_VERIFY ON INACTIVITY_TIMEOUT 60)
  file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${PROJECT_BINARY_DIR}")
endif()

# Qt looks for this suffix. Without it, Android would load its own library with the same name. OpenSSL
# takes the architecture from the end of the target name.
file(WRITE "${openssl_dir}/suffixed.conf"
  "my %targets = ('suffixed-arm64' => { inherit_from => [ 'android-arm64' ], shlib_variant => '_3' });\n")

set(ANDROID_OPENSSL_LIBRARIES "${openssl_dir}/libcrypto_3.so" "${openssl_dir}/libssl_3.so")
set(environment "ANDROID_NDK_ROOT=${CMAKE_ANDROID_NDK}" "PATH=${ANDROID_TOOLCHAIN_ROOT}/bin:$ENV{PATH}")
add_custom_command(
  OUTPUT ${ANDROID_OPENSSL_LIBRARIES}
  COMMAND ${CMAKE_COMMAND} -E env ${environment}
    "${PERL}" Configure suffixed-arm64 --config=suffixed.conf --release shared no-apps no-docs no-tests
    -U__ANDROID_API__ -D__ANDROID_API__=${ANDROID_NATIVE_API_LEVEL}
  COMMAND ${CMAKE_COMMAND} -E env ${environment} "${MAKE}" -s -j${openssl_jobs} build_libs
  COMMAND ${CMAKE_STRIP} --strip-unneeded ${ANDROID_OPENSSL_LIBRARIES}
  WORKING_DIRECTORY "${openssl_dir}"
  COMMENT "Building OpenSSL ${openssl_version}"
  VERBATIM
)
add_custom_target(AndroidOpenSsl DEPENDS ${ANDROID_OPENSSL_LIBRARIES})
