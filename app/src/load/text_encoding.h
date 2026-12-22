// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

// Text of a file in UTF-8, UTF-16, UTF-32 or, as older chess programs write it, Windows-1252 (which includes Latin-1).
QString decodeText(const QByteArray &bytes);
