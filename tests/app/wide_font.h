// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDebug>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QGuiApplication>

#include <algorithm>
#include <utility>

// Width of a word at the size where it is widest, as if the font had 100 pixels. Fonts such as the one of macOS set
// small letters wider apart.
inline double relativeWidth(QFont font)
{
    font.setHintingPreference(QFont::PreferNoHinting); // as Qt Quick lays out its texts, without rounding to pixels
    double widest = 0;
    for (const int size : {11, 13, 16, 100}) {
        font.setPixelSize(size);
        widest = std::max(widest, 100 * QFontMetricsF(font).horizontalAdvance(QStringLiteral("Aussehen")) / size);
    }
    return widest;
}

// The default fonts of the systems differ. This is the one here, stretched to a fixed width, a bit more than DejaVu
// Sans, which is one of the widest. The width does not always grow like the stretch, for example with a font that is
// narrow already, so it is measured.
inline QFont wideFont()
{
    constexpr double target = 540;
    QFont wide = QGuiApplication::font();
    wide.setPixelSize(100);
    int tooNarrow = 20;
    int wideEnough = 400;
    while (wideEnough - tooNarrow > 1) {
        const int stretch = (tooNarrow + wideEnough) / 2;
        wide.setStretch(stretch);
        (relativeWidth(wide) < target ? tooNarrow : wideEnough) = stretch;
    }
    // The nearer one of both
    wide.setStretch(tooNarrow);
    const double below = target - relativeWidth(wide);
    wide.setStretch(wideEnough);
    if (below < relativeWidth(wide) - target)
        wide.setStretch(tooNarrow);

    static bool told = false;
    if (!std::exchange(told, true)) {
        // Explains failures on systems that are not at hand
        const QFont own = QGuiApplication::font();
        qInfo() << "Font:" << QFontInfo(own).family() << QFontInfo(own).styleName() << "relative width" << relativeWidth(own)
                << "stretch" << wide.stretch() << "relative width" << relativeWidth(wide);
    }
    return wide;
}

// Everything that explains why a text does not fit
inline QByteArray describeWidth(const QObject *text)
{
    const QFont font = text->property("font").value<QFont>();
    return text->property("text").toString().toUtf8() + ": " + QByteArray::number(text->property("contentWidth").toDouble()) + " of "
        + QByteArray::number(text->property("width").toDouble()) + ", " + font.family().toUtf8() + ' ' + QByteArray::number(font.pixelSize())
        + " px, stretch " + QByteArray::number(font.stretch());
}
