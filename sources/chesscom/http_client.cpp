// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/http_client.h"

#include <QCoreApplication>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#if QT_CONFIG(ssl)
#include <QSslSocket>
#endif

#include <algorithm>
#include <utility>

using namespace std::chrono_literals;

namespace {

constexpr int maxAttempts = 3;
constexpr int maxRedirects = 3;

// The header contains seconds or a date. Useless values count like none.
std::optional<std::chrono::milliseconds> retryAfter(const QNetworkReply &reply)
{
    constexpr qint64 longest = 24 * 60 * 60 * 1000;
    const QByteArray value = reply.rawHeader("Retry-After").trimmed();
    if (!value.isEmpty() && std::all_of(value.begin(), value.end(), [](char c) { return c >= '0' && c <= '9'; })) {
        bool fits = false;
        const qint64 seconds = value.toLongLong(&fits);
        return std::chrono::milliseconds(fits && seconds < longest / 1000 ? seconds * 1000 : longest);
    }
    QDateTime time = QLocale::c().toDateTime(QString::fromLatin1(value),
                                             QStringLiteral("ddd, dd MMM yyyy hh:mm:ss 'GMT'"));
    if (!time.isValid())
        return std::nullopt;
    time.setTimeZone(QTimeZone::UTC);
    const qint64 wait = QDateTime::currentDateTimeUtc().msecsTo(time);
    return std::chrono::milliseconds(std::clamp<qint64>(wait, 0, longest));
}

SourceError connectionError(const QNetworkReply &reply)
{
    using Code = SourceError::Code;
    Code code = Code::NoConnection;
    switch (reply.error()) {
    case QNetworkReply::SslHandshakeFailedError: code = Code::InsecureConnection; break;
    // Qt reports a timeout like a canceled request.
    case QNetworkReply::OperationCanceledError:
    case QNetworkReply::TimeoutError: code = Code::TimedOut; break;
    case QNetworkReply::UnknownContentError: code = Code::InvalidResponse; break;
    case QNetworkReply::ProtocolUnknownError: // for example a redirect to a file
    case QNetworkReply::InsecureRedirectError: code = Code::RedirectRefused; break;
    case QNetworkReply::TooManyRedirectsError: code = Code::InvalidResponse; break;
    default: break;
    }
    return {code, reply.errorString()};
}

} // namespace

HttpClient::HttpClient(const HttpSettings &settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_cache(settings.cacheFolder, settings.maxCacheBytes)
{
    m_start.setSingleShot(true);
    connect(&m_start, &QTimer::timeout, this, &HttpClient::send);
}

HttpClient::~HttpClient()
{
    dropReply();
}

HttpClient::RequestId HttpClient::get(const QUrl &url, const Caching &caching, Callback callback)
{
    m_queue.push_back({++m_lastId, url, caching, std::move(callback)});
    if (m_queue.size() == 1)
        startNext();
    return m_lastId;
}

void HttpClient::cancel(RequestId id)
{
    const auto entry = std::find_if(m_queue.begin(), m_queue.end(), [id](const Entry &e) { return e.id == id; });
    if (entry == m_queue.end())
        return;
    const bool inProgress = entry == m_queue.begin();
    m_queue.erase(entry);
    if (inProgress) {
        dropReply();
        startNext();
    }
}

void HttpClient::forget(const QUrl &url)
{
    m_cache.remove(url);
}

void HttpClient::startNext()
{
    m_start.stop();
    setWaitingUntil({});
    if (!m_queue.empty())
        m_start.start(0ms);
}

void HttpClient::send()
{
    Entry &entry = m_queue.front();
    m_cached = entry.caching.enabled ? m_cache.find(entry.url) : std::nullopt;
    // A time in the future comes from a wrong clock.
    if (m_cached && entry.caching.freshSince.isValid() && m_cached->confirmed >= entry.caching.freshSince
        && m_cached->confirmed <= QDateTime::currentDateTimeUtc()) {
        finish({.body = m_cached->body, .status = 200});
        return;
    }
    if (!isAllowed(entry.url)) {
        finish({.error = SourceError{SourceError::Code::RedirectRefused, entry.url.toString()}});
        return;
    }
    if (const qint64 wait = QDateTime::currentDateTimeUtc().msecsTo(m_blockedUntil); m_blockedUntil.isValid() && wait > 0) {
        SourceError error{SourceError::Code::RateLimited};
        error.retryAfterSeconds = int((wait + 999) / 1000);
        if (std::chrono::milliseconds(wait) > m_settings.longestWait) {
            finishFromCacheOr(std::move(error), 429);
            return;
        }
        m_start.start(std::chrono::milliseconds(wait));
        setWaitingUntil(m_blockedUntil);
        return;
    }
#if QT_CONFIG(ssl)
    if (entry.url.scheme() == u"https" && !QSslSocket::supportsSsl()) {
        finishFromCacheOr({SourceError::Code::TlsUnavailable, QSslSocket::sslLibraryBuildVersionString()}, 0);
        return;
    }
#endif

    ++entry.attempts;
    QNetworkRequest request(entry.url);
    request.setTransferTimeout(m_settings.timeout);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setMaximumRedirectsAllowed(maxRedirects);
#ifndef Q_OS_WASM
    // In the browser both headers would need a permission from the server (CORS preflight). It
    // sends its own User-Agent and does the same with the ETag in its own cache.
    request.setRawHeader("User-Agent", QStringLiteral("%1/%2").arg(QCoreApplication::applicationName(),
                                                                    QCoreApplication::applicationVersion()).toUtf8());
    if (m_cached && !m_cached->etag.isEmpty())
        request.setRawHeader("If-None-Match", m_cached->etag);
#endif

    m_body.clear();
    m_abortReason.reset();
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, &HttpClient::receive);
    connect(m_reply, &QNetworkReply::redirected, this, &HttpClient::checkRedirect);
    connect(m_reply, &QNetworkReply::finished, this, &HttpClient::handleReply);
    // The browser delivers the body only at the end, but the size is known earlier.
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (std::max(received, total) > m_settings.maxResponseBytes)
            abortReply(SourceError::Code::ResponseTooLarge);
    });
    setWaitingUntil({});
}

void HttpClient::receive()
{
    if (m_abortReason)
        return;
    m_body += m_reply->read(m_settings.maxResponseBytes + 1 - m_body.size());
    if (m_body.size() > m_settings.maxResponseBytes)
        abortReply(SourceError::Code::ResponseTooLarge);
}

void HttpClient::checkRedirect(const QUrl &target)
{
    if (isAllowed(target))
        emit m_reply->redirectAllowed();
    else
        abortReply(SourceError::Code::RedirectRefused, target.toString(QUrl::RemoveUserInfo | QUrl::RemoveQuery));
}

void HttpClient::abortReply(SourceError::Code reason, const QString &details)
{
    if (m_abortReason)
        return;
    m_abortReason = SourceError{reason, details};
    if (m_reply->isRunning())
        m_reply->abort(); // continues in handleReply()
}

void HttpClient::handleReply()
{
    if (!m_abortReason && m_reply->isOpen()) // A timeout closes it.
        receive();
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool failed = m_reply->error() != QNetworkReply::NoError;
    const SourceError networkError = connectionError(*m_reply);
    const QByteArray etag = m_reply->rawHeader("ETag");
    const std::optional<std::chrono::milliseconds> wait = retryAfter(*m_reply);
    const std::optional<SourceError> abortReason = std::exchange(m_abortReason, std::nullopt);
    dropReply();

    const Entry &entry = m_queue.front();
    const QString httpStatus = QStringLiteral("HTTP %1").arg(status);
    const auto retryDelay = m_settings.retryDelay * (1 << (entry.attempts - 1));
    if (abortReason) {
        finish({.status = status, .error = abortReason});
    } else if (status == 304 && m_cached) {
        m_cached->confirmed = QDateTime::currentDateTimeUtc();
        m_cache.store(entry.url, *m_cached);
        finish({.body = m_cached->body, .status = 200});
    } else if (status == 429) {
        handleBusyServer({SourceError::Code::RateLimited, httpStatus}, wait.value_or(10 * retryDelay));
    } else if (status >= 500) {
        if (entry.attempts < maxAttempts)
            m_start.start(retryDelay);
        else
            finishFromCacheOr({SourceError::Code::ServerFailure, httpStatus}, status);
    } else if (status >= 400) {
        finish({.body = std::exchange(m_body, {}), .status = status,
                .error = SourceError{SourceError::Code::ServerFailure, httpStatus}});
    } else if (failed) {
        // The status can be 200 if the connection broke off in the middle.
        finishFromCacheOr(networkError, 0);
    } else if (status != 200) {
        finish({.status = status, .error = SourceError{SourceError::Code::InvalidResponse, httpStatus}});
    } else {
        if (entry.caching.enabled)
            m_cache.store(entry.url, {m_body, etag, QDateTime::currentDateTimeUtc()});
        finish({.body = std::exchange(m_body, {}), .status = status});
    }
}

void HttpClient::handleBusyServer(const SourceError &error, std::chrono::milliseconds wait)
{
    // Applies to all requests, not only to this one.
    m_blockedUntil = QDateTime::currentDateTimeUtc().addDuration(wait);
    if (m_queue.front().attempts < maxAttempts) {
        send();
        return;
    }
    SourceError final = error;
    final.retryAfterSeconds = int((wait + 999ms) / 1s);
    finishFromCacheOr(std::move(final), 429);
}

void HttpClient::finishFromCacheOr(SourceError error, int status)
{
    if (m_cached)
        finish({.body = m_cached->body, .status = 200, .offline = true});
    else
        finish({.status = status, .error = std::move(error)});
}

void HttpClient::finish(const HttpResult &result)
{
    const Callback callback = std::move(m_queue.front().callback);
    m_queue.pop_front();
    m_cached.reset();
    startNext();
    // Last, because it may even delete the client.
    callback(result);
}

void HttpClient::dropReply()
{
    if (!m_reply)
        return;
    QNetworkReply *reply = std::exchange(m_reply, nullptr);
    reply->disconnect(this);
    if (reply->isRunning())
        reply->abort();
    reply->deleteLater();
}

void HttpClient::setWaitingUntil(const QDateTime &time)
{
    if (m_waitingUntil == time)
        return;
    m_waitingUntil = time;
    emit waitingUntilChanged();
}

bool HttpClient::isAllowed(const QUrl &url) const
{
    return std::any_of(m_settings.servers.begin(), m_settings.servers.end(), [&url](const QUrl &server) {
        return url.scheme() == server.scheme() && url.host() == server.host() && url.port(443) == server.port(443);
    });
}
