// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/web/worker_channel.h"

#include <emscripten/bind.h>

namespace {

// The browser only knows JavaScript functions, so the channel travels along as a number.
void receiveMessage(quintptr channel, emscripten::val event)
{
    const emscripten::val data = event["data"];
    if (data.isString())
        emit reinterpret_cast<UciChannel *>(channel)->lineReceived(
            QString::fromStdString(data.as<std::string>()).trimmed());
}

void receiveProgress(quintptr channel, emscripten::val event)
{
    const emscripten::val data = event["data"];
    emit reinterpret_cast<UciChannel *>(channel)->loading(qint64(data["loaded"].as<double>()),
                                                          qint64(data["total"].as<double>()));
}

void receiveError(quintptr channel, emscripten::val event)
{
    const emscripten::val message = event["message"]; // missing if the script cannot be loaded
    emit reinterpret_cast<UciChannel *>(channel)->closed(
        {EngineError::Code::Crashed,
         message.isString() ? QString::fromStdString(message.as<std::string>())
                            : QStringLiteral("Worker script not loadable")});
}

emscripten::val handler(const char *function, UciChannel *channel)
{
    return emscripten::val::module_property(function).call<emscripten::val>(
        "bind", emscripten::val::undefined(), reinterpret_cast<quintptr>(channel));
}

} // namespace

EMSCRIPTEN_BINDINGS(schachanalyse_worker_channel)
{
    emscripten::function("schachanalyseWorkerMessage", &receiveMessage);
    emscripten::function("schachanalyseWorkerProgress", &receiveProgress);
    emscripten::function("schachanalyseWorkerError", &receiveError);
}

WorkerChannel::WorkerChannel(const QString &script, QObject *parent)
    : UciChannel(parent)
    , m_script(script)
{
}

WorkerChannel::~WorkerChannel()
{
    terminate();
}

void WorkerChannel::open()
{
    m_worker = emscripten::val::global("Worker").new_(m_script.toStdString());
    m_worker.set("onmessage", handler("schachanalyseWorkerMessage", this));
    m_worker.set("onerror", handler("schachanalyseWorkerError", this));

    // stockfish.js reports the progress of its download through this port. It reports a failed
    // download nowhere, so UciEngine gives up if there is no progress.
    const emscripten::val channel = emscripten::val::global("MessageChannel").new_();
    m_progress = channel["port1"];
    m_progress.set("onmessage", handler("schachanalyseWorkerProgress", this));
    emscripten::val message = emscripten::val::object();
    message.set("progressPort", channel["port2"]);
    emscripten::val transfer = emscripten::val::array();
    transfer.call<void>("push", channel["port2"]);
    m_worker.call<void>("postMessage", message, transfer);
}

void WorkerChannel::send(const QByteArray &line)
{
    m_worker.call<void>("postMessage", line.toStdString());
}

void WorkerChannel::discard()
{
    terminate();
    disconnect();
    deleteLater();
}

void WorkerChannel::terminate()
{
    if (m_worker.isUndefined())
        return;
    // Messages that are already queued would still arrive otherwise.
    m_worker.set("onmessage", emscripten::val::null());
    m_worker.set("onerror", emscripten::val::null());
    m_progress.set("onmessage", emscripten::val::null());
    m_progress.call<void>("close");
    m_worker.call<void>("terminate");
    m_worker = emscripten::val::undefined();
}
