// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/text_encoding.h"

#include <QStringDecoder>

namespace {

// Bytes 0x80 to 0x9f, the only difference to Latin-1. Qt only knows this encoding on some systems.
constexpr char16_t kWindows1252[] = {
    0x20ac, 0x81, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8d, 0x017d, 0x8f,
    0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x9d, 0x017e, 0x0178};

} // namespace

QString decodeText(const QByteArray &bytes)
{
    // A PGN begins with a bracket, which reveals UTF-16 even without a byte order mark.
    const auto encoding = QStringConverter::encodingForData(bytes, u'[').value_or(QStringConverter::Utf8);
    QStringDecoder decoder(encoding);
    QString text = decoder(bytes);
    if (!decoder.hasError())
        return text;
    text = QString::fromLatin1(bytes);
    for (QChar &character : text) {
        if (character.unicode() >= 0x80 && character.unicode() <= 0x9f)
            character = kWindows1252[character.unicode() - 0x80];
    }
    return text;
}
