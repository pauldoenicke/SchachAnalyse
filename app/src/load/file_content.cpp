// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/file_content.h"

#include "core/notation/pgn_reader.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>

std::optional<QByteArray> readFile(const QUrl &url)
{
    if (url.isLocalFile() && !QFileInfo(url.toLocalFile()).isFile())
        return std::nullopt;
    // Phones and browsers use addresses of their own, which QFile understands as they are.
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    QByteArray content = file.read(core::kMaxPgnBytes + 1);
    if (file.error() != QFileDevice::NoError)
        return std::nullopt;
    return content;
}

QByteArray fingerprintOf(const QByteArray &content)
{
    return QCryptographicHash::hash(content, QCryptographicHash::Sha256);
}
