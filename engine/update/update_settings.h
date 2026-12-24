// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/uci/uci_engine.h"
#include "engine/update/release.h"

#include <QList>
#include <QStorageInfo>
#include <QUrl>

#include <functional>

// Where versions come from and what they may use. The tests replace it.
struct UpdateSettings {
    QUrl api = QUrl(QStringLiteral("https://api.github.com"));
    QUrl site = QUrl(QStringLiteral("https://github.com"));
    // The site redirects downloads to one of these.
    QList<QUrl> storage = {QUrl(QStringLiteral("https://release-assets.githubusercontent.com")),
                           QUrl(QStringLiteral("https://objects.githubusercontent.com"))};
    QString fileName = releaseFileName();
    QString fileExtension = releaseFileExtension();

    std::chrono::milliseconds timeout{30'000}; // without any progress
    // Several times as much as Stockfish needs today
    qint64 maxArchiveBytes = 300'000'000;
    qint64 maxProgramBytes = 500'000'000;
    qint64 maxUnpackedBytes = 700'000'000;
    UciSettings trial = {.startTimeout = std::chrono::milliseconds(20'000)};

    std::function<qint64(const QString &folder)> freeBytes = [](const QString &folder) {
        return QStorageInfo(folder).bytesAvailable();
    };
};
