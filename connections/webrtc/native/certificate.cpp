// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/webrtc/native/certificate.h"

#include <QDateTime>
#include <QScopeGuard>

#include <mbedtls/pk.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include <array>

namespace connections {

namespace {

// The other side sees the name, so it is the one that browsers use as well.
constexpr char kName[] = "CN=WebRTC";
constexpr int kDaysValid = 30;

QByteArray certificateTime(const QDateTime &time)
{
    return time.toString(QStringLiteral("yyyyMMddHHmmss")).toLatin1();
}

} // namespace

Certificate createCertificate()
{
    mbedtls_pk_context key;
    mbedtls_x509write_cert certificate;
    psa_key_id_t keyId = PSA_KEY_ID_NULL;
    mbedtls_pk_init(&key);
    mbedtls_x509write_crt_init(&certificate);
    const auto cleanUp = qScopeGuard([&] {
        mbedtls_x509write_crt_free(&certificate);
        mbedtls_pk_free(&key);
        psa_destroy_key(keyId);
    });

    // RFC 8827, 6.5: Everybody has to support P-256.
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, 256);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_EXPORT | PSA_KEY_USAGE_COPY);

    const QDateTime now = QDateTime::currentDateTimeUtc();
    std::array<unsigned char, 16> serial;
    std::array<unsigned char, 4096> certificateText;
    std::array<unsigned char, 4096> keyText;
    const bool isCreated = psa_crypto_init() == PSA_SUCCESS
        && psa_generate_key(&attributes, &keyId) == PSA_SUCCESS
        && mbedtls_pk_copy_from_psa(keyId, &key) == 0
        && psa_generate_random(serial.data(), serial.size()) == PSA_SUCCESS
        && mbedtls_x509write_crt_set_serial_raw(&certificate, serial.data(), serial.size()) == 0
        && mbedtls_x509write_crt_set_subject_name(&certificate, kName) == 0
        && mbedtls_x509write_crt_set_issuer_name(&certificate, kName) == 0
        && mbedtls_x509write_crt_set_validity(&certificate, certificateTime(now.addDays(-1)).constData(),
                                              certificateTime(now.addDays(kDaysValid)).constData()) == 0;
    if (!isCreated)
        return {};
    mbedtls_x509write_crt_set_md_alg(&certificate, MBEDTLS_MD_SHA256);
    mbedtls_x509write_crt_set_subject_key(&certificate, &key);
    mbedtls_x509write_crt_set_issuer_key(&certificate, &key);
    if (mbedtls_x509write_crt_pem(&certificate, certificateText.data(), certificateText.size()) != 0
        || mbedtls_pk_write_key_pem(&key, keyText.data(), keyText.size()) != 0)
        return {};
    return {reinterpret_cast<const char *>(certificateText.data()), reinterpret_cast<const char *>(keyText.data())};
}

} // namespace connections
