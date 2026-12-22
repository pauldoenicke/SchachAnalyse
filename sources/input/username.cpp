// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/input/username.h"

#include <QRegularExpression>

bool isUsername(const QString &text)
{
    // New names have 3 to 25 characters. The larger limits leave room for old accounts.
    static const QRegularExpression pattern(QStringLiteral("\\A[A-Za-z0-9_][A-Za-z0-9_-]{0,49}\\z"));
    return pattern.match(text).hasMatch();
}
