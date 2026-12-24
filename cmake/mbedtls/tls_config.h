// SPDX-License-Identifier: GPL-3.0-or-later
// Added to the default configuration of Mbed TLS, see WebRtc.cmake.

// libdatachannel needs it to compile, even without media.
#define MBEDTLS_SSL_DTLS_SRTP

// Data channels use DTLS 1.2 and one handshake per connection.
#undef MBEDTLS_SSL_PROTO_TLS1_3
#undef MBEDTLS_SSL_RENEGOTIATION
#undef MBEDTLS_SSL_SESSION_TICKETS
#undef MBEDTLS_SSL_DTLS_CONNECTION_ID

// Everybody has a certificate with a key on the curve P-256, see RFC 8827, 6.5.
#undef MBEDTLS_KEY_EXCHANGE_PSK_ENABLED
#undef MBEDTLS_KEY_EXCHANGE_ECDHE_PSK_ENABLED
#undef MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#undef MBEDTLS_X509_RSASSA_PSS_SUPPORT
