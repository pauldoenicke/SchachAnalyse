// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/base62.h"

#include <algorithm>
#include <array>

namespace connections {

namespace {

constexpr char kDigits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
constexpr int kBlock = 8;
// Characters for 0 to 8 bytes
constexpr std::array<int, kBlock + 1> kLengths = {0, 2, 3, 5, 6, 7, 9, 10, 11};

} // namespace

int base62Digit(char character)
{
    if (character >= '0' && character <= '9')
        return character - '0';
    if (character >= 'A' && character <= 'Z')
        return character - 'A' + 10;
    return character >= 'a' && character <= 'z' ? character - 'a' + 36 : -1;
}

QByteArray toBase62(const QByteArray &bytes)
{
    QByteArray text;
    for (qsizetype start = 0; start < bytes.size(); start += kBlock) {
        const int size = int(std::min<qsizetype>(kBlock, bytes.size() - start));
        quint64 number = 0;
        for (int i = 0; i < size; ++i)
            number = number << 8 | uchar(bytes[start + i]);
        QByteArray digits(kLengths[size], '0');
        for (auto digit = digits.rbegin(); digit != digits.rend(); ++digit, number /= 62)
            *digit = kDigits[number % 62];
        text += digits;
    }
    return text;
}

std::optional<QByteArray> fromBase62(const QByteArray &text)
{
    QByteArray bytes;
    for (qsizetype start = 0; start < text.size(); start += kLengths[kBlock]) {
        const QByteArray digits = text.mid(start, kLengths[kBlock]);
        const auto length = std::find(kLengths.begin(), kLengths.end(), digits.size());
        if (length == kLengths.end())
            return std::nullopt;
        const int size = int(length - kLengths.begin());
        const quint64 largest = ~quint64(0) >> 8 * (kBlock - size);
        quint64 number = 0;
        for (const char character : digits) {
            const int digit = base62Digit(character);
            if (digit < 0 || number > (largest - digit) / 62)
                return std::nullopt;
            number = number * 62 + digit;
        }
        for (int i = size - 1; i >= 0; --i)
            bytes.append(char(number >> 8 * i));
    }
    return bytes;
}

} // namespace connections
