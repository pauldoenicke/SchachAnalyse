// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings/tinted_image_provider.h"

#include <QFile>
#include <QPainter>
#include <QSvgRenderer>

QImage TintedImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QFile file(QStringLiteral(":/") + id.section(u'/', 1));
    QByteArray data = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    data.replace("currentColor", '#' + id.section(u'/', 0, 0).toLatin1());

    // A window without a height yet asks for an empty picture.
    QImage image(requestedSize.expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QSvgRenderer svg(data);
    // Covers the whole picture. The ground of a landscape stays visible, whatever is cut off.
    QRectF area({}, svg.viewBoxF().size().scaled(image.size(), Qt::KeepAspectRatioByExpanding));
    area.moveLeft((image.width() - area.width()) / 2);
    area.moveBottom(image.height());
    QPainter painter(&image);
    svg.render(&painter, area);
    *size = image.size();
    return image;
}
