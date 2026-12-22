// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QQuickImageProvider>

class PieceSets;

// Draws pieces at the requested size, for example image://pieces/soft/wK.
class PieceImageProvider : public QQuickImageProvider
{
public:
    explicit PieceImageProvider(const PieceSets *sets);

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    const PieceSets *sets_;
};
