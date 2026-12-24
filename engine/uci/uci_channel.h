// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

// Connection to exactly one running engine: a process or a web worker. The destructor ends the
// engine and waits for it briefly.
class UciChannel : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual void open() = 0;
    virtual void send(const QByteArray &line) = 0;
    // Ends the engine without waiting. No signals follow, and the object deletes itself. If its parent is deleted
    // before that, the destructor only waits for the rest of the time.
    virtual void discard() = 0;

signals:
    // Progress of a download in bytes, before the first line.
    void loading(qint64 received, qint64 total);
    void lineReceived(const QString &line);
    // The engine did not start or ended on its own. Never emitted from within open().
    void closed(const EngineError &error);
};
