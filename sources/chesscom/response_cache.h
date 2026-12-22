// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QUrl>

#include <optional>

struct CachedResponse {
    QByteArray body;
    QByteArray etag;
    QDateTime confirmed; // when the server last sent or confirmed it
};

// Answers on disk, compressed, one file per address. The least recently used ones go first once
// the limit is reached. Errors are not reported, the cache then simply stays empty.
class ResponseCache
{
public:
    // Without a folder, nothing is stored.
    ResponseCache(const QString &folder, qint64 maxBytes);

    std::optional<CachedResponse> find(const QUrl &url) const;
    void store(const QUrl &url, const CachedResponse &response);
    void remove(const QUrl &url);

private:
    QString fileName(const QUrl &url) const;
    void removeOldest();

    QString m_folder;
    qint64 m_maxBytes;
};
