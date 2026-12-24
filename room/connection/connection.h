// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>

#include <functional>
#include <memory>

namespace room {

// Way for messages between a host and one participant. Everything else in room/ only knows this interface, so it does
// not matter what is behind it: a data channel of WebRTC, a WebSocket, or nothing but memory.
//
// The only promise: what arrives is complete and in order. Messages may take any time. If one cannot arrive any more,
// none after it arrives either, and the connection is lost. Encryption is the task of the implementation as well,
// because the secret of the invitation is sent through it.
//
// Deleting the object closes the connection. What was sent just before should still go out, but nothing relies on it.
// See discard().
class Connection : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // Only between opened() and lost().
    virtual void send(const QByteArray &message) = 0;

signals:
    // No signal is ever emitted from within send() or before the creator has returned the object.
    void opened();
    void received(const QByteArray &message);
    // The connection could not be made or is gone for good, for whatever reason. Nothing follows. Short interruptions
    // that the implementation can repair do not belong here.
    void lost();
};

// Deletes a connection whose signals nobody wants any more. Not at once, because it may be just emitting the one that
// led here.
void discard(std::unique_ptr<Connection> connection);

// Starts a new attempt to reach the host. The participant calls it again after a connection was lost.
using Dial = std::function<std::unique_ptr<Connection>()>;

} // namespace room
