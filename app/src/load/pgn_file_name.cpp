// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/pgn_file_name.h"

#include <QRegularExpression>

QString pgnFileName(const QString &title)
{
    static const QRegularExpression unsafe(QStringLiteral(R"([^\w -]+)"), QRegularExpression::UseUnicodePropertiesOption);
    QString name = QString(title).remove(unsafe).left(80);
    // Not half a character at the end
    if (!name.isEmpty() && name.back().isHighSurrogate())
        name.chop(1);
    return name.trimmed() + QStringLiteral(".pgn");
}
