// SPDX-License-Identifier: GPL-3.0-or-later
#include "menu/key_names.h"

#include <QKeySequence>
#include <QRegularExpression>

QString KeyNames::text(const QVariant &keys) const
{
    const QKeySequence sequence = keys.typeId() == QMetaType::QString
        ? QKeySequence(keys.toString())
        : QKeySequence(static_cast<QKeySequence::StandardKey>(keys.toInt()));
#ifdef Q_OS_APPLE
    // Symbols, the same in every language
    return sequence.toString(QKeySequence::NativeText);
#else
    QStringList parts = sequence.toString(QKeySequence::PortableText).split(QLatin1Char('+'));
    for (QString &part : parts) {
        if (part == QLatin1String("Ctrl"))
            part = tr("Strg");
        else if (part == QLatin1String("Shift"))
            part = tr("Umschalt");
        else if (part == QLatin1String("Home"))
            part = tr("Pos1");
        else if (part == QLatin1String("End"))
            part = tr("Ende");
        else if (part == QLatin1String("Left"))
            part = tr("Pfeil links");
        else if (part == QLatin1String("Right"))
            part = tr("Pfeil rechts");
    }
    return parts.join(QLatin1Char('+'));
#endif
}

QString KeyNames::withoutMark(const QString &name) const
{
    static const QRegularExpression mark(QStringLiteral("&(.)"));
    return QString(name).replace(mark, QStringLiteral("\\1"));
}
