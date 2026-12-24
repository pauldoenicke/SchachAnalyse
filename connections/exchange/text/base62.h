// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

#include <optional>

// Bytes as letters and digits only. No messenger changes them, takes them for formatting or breaks them at a special
// character, and a double click selects all of them. Eight bytes become eleven characters, about as short as Base64.
namespace connections {

QByteArray toBase62(const QByteArray &bytes);
// Empty if this is not a result of toBase62().
std::optional<QByteArray> fromBase62(const QByteArray &text);

// Value of a single character, or -1
int base62Digit(char character);

} // namespace connections
