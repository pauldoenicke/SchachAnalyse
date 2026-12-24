// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>

// A Stockfish the user can choose.
struct EngineVariant {
    QString id; // stable, suitable for settings
    qint64 downloadSize = 0; // bytes without compression, 0 if it is already installed
    QString version = {}; // "19", only where the user can add versions
};

// Falls back to the default, the first variant, if the ID is unknown.
EngineVariant chooseVariant(const QList<EngineVariant> &variants, const QString &id);
