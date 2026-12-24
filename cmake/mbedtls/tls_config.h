// SPDX-License-Identifier: GPL-3.0-or-later
// Added to the default configuration of Mbed TLS, see WebRtc.cmake.

// libdatachannel needs it to compile, even without media.
#define MBEDTLS_SSL_DTLS_SRTP

// Data channels use DTLS 1.2 and one handshake per connection.
#undef MBEDTLS_SSL_PROTO_TLS1_3
#undef MBEDTLS_SSL_RENEGOTIATION
#undef MBEDTLS_SSL_SESSION_TICKETS
