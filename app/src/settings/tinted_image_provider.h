// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QQuickImageProvider>

// Draws icons and backgrounds in a color of the theme, for example
// image://tinted/10313f/icons/navigation/first.svg. The color replaces currentColor in the file.
class TintedImageProvider : public QQuickImageProvider
{
public:
    TintedImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
