// SPDX-License-Identifier: GPL-3.0-or-later
// Added to the default configuration of the cryptography in Mbed TLS, see WebRtc.cmake.

// Several connections use the library in different threads at the same time.
#define MBEDTLS_THREADING_C
#define MBEDTLS_THREADING_PTHREAD

#undef MBEDTLS_SELF_TEST

// Nothing uses RSA or passwords shared in advance.
#undef PSA_WANT_ALG_TLS12_PSK_TO_MS
#undef PSA_WANT_ALG_RSA_OAEP
#undef PSA_WANT_ALG_RSA_PKCS1V15_CRYPT
#undef PSA_WANT_ALG_RSA_PKCS1V15_SIGN
#undef PSA_WANT_ALG_RSA_PSS
#undef PSA_WANT_KEY_TYPE_RSA_PUBLIC_KEY
#undef PSA_WANT_KEY_TYPE_RSA_KEY_PAIR_BASIC
#undef PSA_WANT_KEY_TYPE_RSA_KEY_PAIR_IMPORT
#undef PSA_WANT_KEY_TYPE_RSA_KEY_PAIR_EXPORT
#undef PSA_WANT_KEY_TYPE_RSA_KEY_PAIR_GENERATE
