// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/update_error.h"

#include <QHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <chrono>
#include <optional>

class QFileDevice;
class QIODevice;
class QNetworkReply;

// Fetches one address after another and only talks to known servers, also after a redirect.
class HttpTransfer : public QObject
{
    Q_OBJECT

public:
    explicit HttpTransfer(std::chrono::milliseconds timeout, QObject *parent = nullptr);
    ~HttpTransfer() override;

    // Writes the answer to target, at most maxBytes in total. Ends with exactly one finished(), unless it is cancelled.
    // Both must stay valid until then.
    void get(const QUrl &url, const QList<QUrl> &servers, QIODevice *target, qint64 maxBytes);
    // Continues after what the file already contains. If the server does not support that, begins at the start.
    void resume(const QUrl &url, const QList<QUrl> &servers, QFileDevice *file, qint64 maxBytes);
    void cancel();

signals:
    // Bytes in the target so far
    void progressed(qint64 bytes);
    void finished(const std::optional<UpdateError> &error);

private:
    void send(const QUrl &url, qint64 offset);
    void receive();
    void checkRedirect(const QUrl &target);
    void handleReply();
    void abort(const UpdateError &reason);
    void dropReply();
    bool isAllowed(const QUrl &url) const;

    const std::chrono::milliseconds timeout_;
    QNetworkAccessManager network_;
    QPointer<QNetworkReply> reply_;
    QUrl url_;
    QList<QUrl> servers_;
    QIODevice *target_ = nullptr;
    QFileDevice *file_ = nullptr; // the same as target_, only when continuing
    qint64 maxBytes_ = 0;
    qint64 offset_ = 0; // asked for
    qint64 bytes_ = 0; // in the target
    bool receiving_ = false; // The answer has turned out to be the right one.
    std::optional<UpdateError> abortReason_;
};
