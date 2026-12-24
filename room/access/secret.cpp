// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/access/secret.h"

#include <QRandomGenerator>

#include <algorithm>
#include <array>

namespace room {

namespace {

constexpr int kDigits = 32;

} // namespace

QByteArray createSecret()
{
    std::array<quint32, kDigits / 8> random;
    QRandomGenerator::system()->fillRange(random.data(), random.size());
    return QByteArray::fromRawData(reinterpret_cast<const char *>(random.data()), sizeof random).toHex();
}

bool isSecret(const QByteArray &text)
{
    return text.size() == kDigits && std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

bool isSameSecret(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    // Without volatile, the compiler could stop at the first difference.
    volatile unsigned char difference = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        difference = difference | static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

} // namespace room
