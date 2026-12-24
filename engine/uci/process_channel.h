// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/uci/line_splitter.h"
#include "engine/uci/uci_channel.h"

#include <QDeadlineTimer>
#include <QProcess>

// Engine as a separate program. If the app dies, Stockfish sees the end of its input and exits
// as well.
class ProcessChannel final : public UciChannel
{
    Q_OBJECT

public:
    ProcessChannel(const QString &program, const QStringList &arguments, QObject *parent);
    ~ProcessChannel() override;

    void open() override;
    void send(const QByteArray &line) override;
    void discard() override;

private:
    void askToExit();
    void readLines();
    void reportEnd(int exitCode, QProcess::ExitStatus status);

    QProcess m_process{this};
    LineSplitter m_splitter;
    QString m_lastLine;
    // Until then the engine may exit on its own, afterwards it is killed.
    QDeadlineTimer m_exitDeadline{QDeadlineTimer::Forever};
};
