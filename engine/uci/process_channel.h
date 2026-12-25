// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/uci/line_splitter.h"
#include "engine/uci/memory_pages.h"
#include "engine/uci/uci_channel.h"

#include <QDeadlineTimer>
#include <QProcess>

// Engine as a separate program. If the app dies, Stockfish sees the end of its input and exits
// as well.
class ProcessChannel final : public UciChannel
{
    Q_OBJECT

public:
    // Only the tests change the size of the memory pages.
    ProcessChannel(const QString &program, const QStringList &arguments, QObject *parent, qint64 pageSize = memoryPageSize());
    ~ProcessChannel() override;

    void open() override;
    void send(const QByteArray &line) override;
    void discard() override;

private:
    void askToExit();
    void readLines();
    // The system has refused the program because of the memory pages.
    bool isRefused() const;
    void reportEnd(int exitCode, QProcess::ExitStatus status);

    QProcess m_process{this};
    LineSplitter m_splitter;
    const qint64 m_pageSize;
    bool m_hasStarted = false; // has answered like an engine
    QString m_lastLine;
    // Until then the engine may exit on its own, afterwards it is killed.
    QDeadlineTimer m_exitDeadline{QDeadlineTimer::Forever};
};
