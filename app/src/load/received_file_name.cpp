// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/received_file_name.h"

#include <QRegularExpression>

namespace {

constexpr int kLongest = 100;

} // namespace

QString receivedFileName(const QString &given)
{
    // Control characters, also those that turn the direction of the text, and what some systems do not accept
    static const QRegularExpression unsafe(QStringLiteral(R"([\p{C}\x{FFFD}:*?"<>|]+)"), QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression separator(QStringLiteral(R"([/\\])"));
    QString name = given.section(separator, -1).remove(unsafe).trimmed();
    if (name.size() > kLongest) {
        // The end tells what kind of file it is.
        const qsizetype dot = name.lastIndexOf(u'.');
        const QString suffix = dot >= name.size() - 5 ? name.sliced(dot) : QString();
        name = name.left(kLongest - suffix.size());
        if (name.back().isHighSurrogate()) // not half a character
            name.chop(1);
        name = name.trimmed() + suffix;
    }
    return name == u"." || name == u".." ? QString() : name;
}
