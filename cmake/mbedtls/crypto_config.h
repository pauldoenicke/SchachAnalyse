// SPDX-License-Identifier: GPL-3.0-or-later
// Added to the default configuration of the cryptography in Mbed TLS, see WebRtc.cmake.

// Several connections use the library in different threads at the same time.
#define MBEDTLS_THREADING_C
#define MBEDTLS_THREADING_PTHREAD
