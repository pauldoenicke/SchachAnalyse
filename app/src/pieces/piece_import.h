// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QUrl>

struct PieceImport
{
    QHash<QString, QByteArray> images; // piece such as wK to the contents of its file
    QString problem; // empty if all twelve images are usable
};

// All twelve pieces such as wK
QStringList pieceCodes();

PieceImport readPieceFolder(const QUrl &folder);
PieceImport readPieceFiles(const QList<QUrl> &files);
