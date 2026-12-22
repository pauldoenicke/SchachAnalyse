// SPDX-License-Identifier: GPL-3.0-or-later
#include "pieces/piece_image_provider.h"

#include "pieces/piece_sets.h"

#include <QPainter>
#include <QSvgRenderer>

PieceImageProvider::PieceImageProvider(const PieceSets *sets)
    : QQuickImageProvider(QQuickImageProvider::Image), sets_(sets)
{
}

QImage PieceImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString set = id.section(u'/', 0, 0);
    // Without the revision after the question mark
    const QString piece = id.section(u'/', 1).section(u'?', 0, 0);
    const QByteArray data = sets_->image(set, piece);

    QImage image(requestedSize.isEmpty() ? QSize(90, 90) : requestedSize, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    if (QImage bitmap; bitmap.loadFromData(data, "PNG")) {
        bitmap = bitmap.scaled(image.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        painter.drawImage((image.width() - bitmap.width()) / 2, (image.height() - bitmap.height()) / 2, bitmap);
    } else {
        QSvgRenderer svg(data);
        svg.setAspectRatioMode(Qt::KeepAspectRatio);
        svg.render(&painter);
    }
    painter.end();
    *size = image.size();
    return image;
}
