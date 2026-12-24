// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/http_transfer.h"

#include <QCoreApplication>
#include <QFileDevice>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslSocket>

#include <algorithm>
#include <utility>

namespace {

constexpr int kMaxRedirects = 3;
constexpr qint64 kBufferBytes = 1024 * 1024;

using Code = UpdateError::Code;

Code connectionError(QNetworkReply::NetworkError error, bool hasReceived)
{
    switch (error) {
    case QNetworkReply::SslHandshakeFailedError: return Code::InsecureConnection;
    case QNetworkReply::ProtocolUnknownError: // for example a redirect to a file
    case QNetworkReply::InsecureRedirectError:
    case QNetworkReply::TooManyRedirectsError: return Code::RedirectRefused;
    default: return hasReceived ? Code::ConnectionLost : Code::NoConnection;
    }
}

// GitHub says when the next request is possible. Useless values count like none.
QDateTime retryTime(const QNetworkReply &reply)
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const qint64 wait = reply.rawHeader("retry-after").toLongLong();
    const QDateTime time = wait > 0 ? now.addSecs(std::min<qint64>(wait, 86400 * 2))
                                    : QDateTime::fromSecsSinceEpoch(reply.rawHeader("x-ratelimit-reset").toLongLong());
    return time > now && time < now.addDays(2) ? time : QDateTime();
}

} // namespace

HttpTransfer::HttpTransfer(std::chrono::milliseconds timeout, QObject *parent) : QObject(parent), timeout_(timeout)
{
}

HttpTransfer::~HttpTransfer()
{
    dropReply();
}

void HttpTransfer::get(const QUrl &url, const QList<QUrl> &servers, QIODevice *target, qint64 maxBytes)
{
    cancel();
    servers_ = servers;
    target_ = target;
    file_ = nullptr;
    maxBytes_ = maxBytes;
    send(url, 0);
}

void HttpTransfer::resume(const QUrl &url, const QList<QUrl> &servers, QFileDevice *file, qint64 maxBytes)
{
    cancel();
    servers_ = servers;
    target_ = file;
    file_ = file;
    maxBytes_ = maxBytes;
    send(url, file->size());
}

void HttpTransfer::cancel()
{
    dropReply();
}

void HttpTransfer::send(const QUrl &url, qint64 offset)
{
    url_ = url;
    offset_ = offset;
    bytes_ = 0;
    receiving_ = false;
    abortReason_.reset();
    std::optional<UpdateError> refused;
    if (!isAllowed(url))
        refused = {Code::RedirectRefused, url.toString()};
    else if (url.scheme() == u"https" && !QSslSocket::supportsSsl())
        refused = {Code::InsecureConnection, QSslSocket::sslLibraryBuildVersionString()};
    if (refused) {
        QMetaObject::invokeMethod(this, [this, refused] { emit finished(refused); }, Qt::QueuedConnection);
        return;
    }

    QNetworkRequest request(url);
    request.setTransferTimeout(timeout_);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setMaximumRedirectsAllowed(kMaxRedirects);
    request.setRawHeader("User-Agent", QStringLiteral("%1/%2").arg(QCoreApplication::applicationName(),
                                                                    QCoreApplication::applicationVersion()).toUtf8());
    // The numbers of bytes have to be those of the file.
    request.setRawHeader("Accept-Encoding", "identity");
    if (offset > 0)
        request.setRawHeader("Range", "bytes=" + QByteArray::number(offset) + '-');
    reply_ = network_.get(request);
    reply_->setReadBufferSize(kBufferBytes);
    connect(reply_, &QNetworkReply::readyRead, this, &HttpTransfer::receive);
    connect(reply_, &QNetworkReply::redirected, this, &HttpTransfer::checkRedirect);
    connect(reply_, &QNetworkReply::finished, this, &HttpTransfer::handleReply);
}

void HttpTransfer::receive()
{
    const int status = reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (abortReason_ || (status != 200 && status != 206))
        return;
    if (!receiving_) {
        // Otherwise the server sends everything from the start, or something that nobody has asked for.
        const bool continues = status == 206 && offset_ > 0
            && reply_->rawHeader("content-range").startsWith("bytes " + QByteArray::number(offset_) + '-');
        if (status == 206 && !continues) {
            abort({Code::InvalidAnswer, QStringLiteral("Unexpected part of the file")});
            return;
        }
        bytes_ = continues ? offset_ : 0;
        if (file_ && !(file_->resize(bytes_) && file_->seek(bytes_))) {
            abort({Code::CannotWrite, file_->errorString()});
            return;
        }
        receiving_ = true;
    }
    const qint64 before = bytes_;
    while (reply_->bytesAvailable() > 0) {
        const QByteArray data = reply_->read(kBufferBytes);
        if (bytes_ + data.size() > maxBytes_) {
            abort({Code::TooLarge, QStringLiteral("More than %1 bytes").arg(maxBytes_)});
            return;
        }
        if (target_->write(data) != data.size()) {
            abort({Code::CannotWrite, target_->errorString()});
            return;
        }
        bytes_ += data.size();
    }
    if (bytes_ > before)
        emit progressed(bytes_);
}

void HttpTransfer::checkRedirect(const QUrl &target)
{
    if (isAllowed(target))
        emit reply_->redirectAllowed();
    else
        abort({Code::RedirectRefused, target.toString(QUrl::RemoveUserInfo | QUrl::RemoveQuery)});
}

void HttpTransfer::abort(const UpdateError &reason)
{
    if (abortReason_)
        return;
    abortReason_ = reason;
    if (reply_->isRunning())
        reply_->abort(); // continues in handleReply()
}

void HttpTransfer::handleReply()
{
    if (!abortReason_ && reply_->isOpen()) // A timeout closes it.
        receive();
    if (!reply_)
        return;
    const int status = reply_->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QNetworkReply::NetworkError networkError = reply_->error();
    const QString httpStatus = QStringLiteral("HTTP %1").arg(status);
    std::optional<UpdateError> error;
    if (abortReason_) {
        error = abortReason_;
    } else if (status == 429 || (status == 403 && (reply_->rawHeader("x-ratelimit-remaining") == "0"
                                                   || reply_->hasRawHeader("retry-after")))) {
        error = {Code::RateLimited, httpStatus, retryTime(*reply_)};
    } else if (status == 416 && offset_ > 0) {
        // What is there does not belong to this file.
        dropReply();
        send(url_, 0);
        return;
    } else if (status >= 400) {
        error = {Code::ServerFailure, httpStatus};
    } else if (networkError != QNetworkReply::NoError) {
        error = {connectionError(networkError, receiving_), reply_->errorString()};
    } else if (status != 200 && status != 206) {
        error = {Code::InvalidAnswer, httpStatus};
    }
    dropReply();
    emit finished(error);
}

void HttpTransfer::dropReply()
{
    if (!reply_)
        return;
    QNetworkReply *reply = std::exchange(reply_, nullptr);
    reply->disconnect(this);
    if (reply->isRunning())
        reply->abort();
    reply->deleteLater();
}

bool HttpTransfer::isAllowed(const QUrl &url) const
{
    return std::ranges::any_of(servers_, [&url](const QUrl &server) {
        return url.scheme() == server.scheme() && url.host() == server.host() && url.port(443) == server.port(443);
    });
}
