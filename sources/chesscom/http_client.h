// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/response_cache.h"
#include "sources/source_error.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <chrono>
#include <deque>
#include <functional>
#include <optional>

class QNetworkReply;

struct HttpSettings {
    QList<QUrl> servers; // Requests and redirects to any other scheme, host or port are refused.
    QString cacheFolder; // empty: without a cache
    qint64 maxCacheBytes = 100 * 1024 * 1024;
    qint64 maxResponseBytes = 64 * 1024 * 1024;
    std::chrono::milliseconds timeout{30'000}; // without any progress
    std::chrono::milliseconds retryDelay{1'000}; // before the first retry, doubles each time
    std::chrono::milliseconds longestWait{120'000}; // Longer requests to wait fail right away.
};

struct HttpResult {
    QByteArray body = {}; // with a 4xx status the explanation of the server
    int status = 0; // of the server, 0 if there was no answer
    bool offline = false; // The server did not answer, the body is an older one from the cache.
    std::optional<SourceError> error = {};
};

// Sends GET requests strictly one after another, as Chess.com asks for.
class HttpClient : public QObject
{
    Q_OBJECT

public:
    using RequestId = quint64;
    using Callback = std::function<void(const HttpResult &)>;

    struct Caching {
        bool enabled = true;
        // A cached answer that was confirmed after this time is used without asking the server.
        QDateTime freshSince = {};
    };

    explicit HttpClient(const HttpSettings &settings, QObject *parent = nullptr);
    ~HttpClient() override;

    // The callback never runs before get() returns.
    RequestId get(const QUrl &url, const Caching &caching, Callback callback);
    // Afterwards the callback does not run any more. Unknown numbers are ignored.
    void cancel(RequestId id);
    // For answers that turned out to be useless. Otherwise the server would confirm them again and again.
    void forget(const QUrl &url);

    // Set while the client waits because the server asked it to, otherwise invalid.
    QDateTime waitingUntil() const { return m_waitingUntil; }

signals:
    void waitingUntilChanged();

private:
    struct Entry {
        RequestId id;
        QUrl url;
        Caching caching;
        Callback callback;
        int attempts = 0;
    };

    void startNext();
    void send();
    void receive();
    void checkRedirect(const QUrl &target);
    void handleReply();
    void handleBusyServer(const SourceError &error, std::chrono::milliseconds wait);
    void abortReply(SourceError::Code reason, const QString &details = {});
    void finishFromCacheOr(SourceError error, int status);
    void finish(const HttpResult &result);
    void dropReply();
    void setWaitingUntil(const QDateTime &time);
    bool isAllowed(const QUrl &url) const;

    HttpSettings m_settings;
    ResponseCache m_cache;
    QNetworkAccessManager m_network;
    std::deque<Entry> m_queue; // The first one is in progress.
    RequestId m_lastId = 0;
    QTimer m_start; // runs until the first request may be sent
    QPointer<QNetworkReply> m_reply;
    QByteArray m_body;
    std::optional<SourceError> m_abortReason;
    std::optional<CachedResponse> m_cached; // for the first request
    QDateTime m_blockedUntil; // by the server
    QDateTime m_waitingUntil;
};
