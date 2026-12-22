// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/uci/uci_channel.h"

#include <emscripten/val.h>

// Stockfish in a web worker. Every message is one line.
class WorkerChannel final : public UciChannel
{
    Q_OBJECT

public:
    WorkerChannel(const QString &script, QObject *parent);
    ~WorkerChannel() override;

    void open() override;
    void send(const QByteArray &line) override;
    void discard() override;

private:
    void terminate();

    const QString m_script;
    emscripten::val m_progress = emscripten::val::undefined();
    emscripten::val m_worker = emscripten::val::undefined();
};
