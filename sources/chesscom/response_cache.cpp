// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/response_cache.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace {

constexpr quint32 formatVersion = 0x53410001; // increase after changes to the format
constexpr auto streamVersion = QDataStream::Qt_6_5;

} // namespace

ResponseCache::ResponseCache(const QString &folder, qint64 maxBytes) : m_folder(folder), m_maxBytes(maxBytes) { }

std::optional<CachedResponse> ResponseCache::find(const QUrl &url) const
{
    if (m_folder.isEmpty())
        return std::nullopt;
    QFile file(fileName(url));
    if (!file.open(QIODevice::ReadWrite | QIODevice::ExistingOnly))
        return std::nullopt;
    QDataStream in(&file);
    in.setVersion(streamVersion);
    quint32 version = 0;
    in >> version;
    if (version != formatVersion)
        return std::nullopt;
    CachedResponse response;
    QByteArray compressed;
    in >> response.etag >> response.confirmed >> compressed;
    if (in.status() != QDataStream::Ok)
        return std::nullopt;
    response.body = qUncompress(compressed);
    if (response.body.isEmpty())
        return std::nullopt;
    file.setFileTime(QDateTime::currentDateTimeUtc(), QFileDevice::FileModificationTime);
    return response;
}

void ResponseCache::store(const QUrl &url, const CachedResponse &response)
{
    if (m_folder.isEmpty() || !QDir().mkpath(m_folder))
        return;
    QSaveFile file(fileName(url));
    if (!file.open(QIODevice::WriteOnly))
        return;
    QDataStream out(&file);
    out.setVersion(streamVersion);
    out << formatVersion << response.etag << response.confirmed << qCompress(response.body);
    if (out.status() == QDataStream::Ok && file.commit())
        removeOldest();
}

void ResponseCache::remove(const QUrl &url)
{
    if (!m_folder.isEmpty())
        QFile::remove(fileName(url));
}

QString ResponseCache::fileName(const QUrl &url) const
{
    const QByteArray hash = QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha256);
    return m_folder + u'/' + QString::fromLatin1(hash.toHex()) + QStringLiteral(".response");
}

void ResponseCache::removeOldest()
{
    const QFileInfoList files = QDir(m_folder).entryInfoList({QStringLiteral("*.response")}, QDir::Files, QDir::Time);
    qint64 total = 0;
    for (const QFileInfo &file : files) { // newest first
        total += file.size();
        if (total > m_maxBytes)
            QFile::remove(file.filePath());
    }
}
