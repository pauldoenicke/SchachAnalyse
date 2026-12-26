// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/process_channel.h"

#include <QFileInfo>
#include <QTimer>

namespace {

constexpr int exitTimeoutMs = 1000;

} // namespace

ProcessChannel::ProcessChannel(const QString &program, const QStringList &arguments,
                               QObject *parent, qint64 pageSize)
    : UciChannel(parent), m_pageSize(pageSize)
{
    m_process.setProgram(program);
    m_process.setArguments(arguments);
    // Error messages arrive as text between the lines and explain a crash.
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &ProcessChannel::readLines);
    connect(&m_process, &QProcess::finished, this, &ProcessChannel::reportEnd,
            Qt::QueuedConnection);
    connect(
        &m_process, &QProcess::errorOccurred, this,
        [this](QProcess::ProcessError error) {
            // All other errors are followed by finished.
            if (error == QProcess::FailedToStart)
                emit closed({isRefused() ? EngineError::Code::NotForThisDevice : EngineError::Code::ProgramNotStartable,
                             m_process.errorString()});
        },
        Qt::QueuedConnection);
}

ProcessChannel::~ProcessChannel()
{
    m_process.disconnect(this);
    if (m_process.state() == QProcess::NotRunning)
        return;
    askToExit();
    if (!m_process.waitForFinished(static_cast<int>(m_exitDeadline.remainingTime()))) {
        m_process.kill();
        m_process.waitForFinished(exitTimeoutMs);
    }
}

void ProcessChannel::open()
{
    if (QFileInfo::exists(m_process.program())) {
        m_process.start();
        return;
    }
    QMetaObject::invokeMethod(
        this,
        [this] { emit closed({EngineError::Code::ProgramMissing, m_process.program()}); },
        Qt::QueuedConnection);
}

void ProcessChannel::send(const QByteArray &line)
{
    if (m_process.state() != QProcess::NotRunning)
        m_process.write(line + '\n');
}

void ProcessChannel::discard()
{
    m_process.disconnect(this);
    disconnect();
    if (m_process.state() == QProcess::NotRunning) {
        deleteLater();
        return;
    }
    connect(&m_process, &QProcess::finished, this, &QObject::deleteLater);
    askToExit();
    QTimer::singleShot(exitTimeoutMs, &m_process, &QProcess::kill);
}

void ProcessChannel::askToExit()
{
    if (!m_exitDeadline.isForever())
        return;
    m_exitDeadline.setRemainingTime(exitTimeoutMs);
    send("quit");
    // Otherwise it would only be sent by the event loop, which may not run any more.
    m_process.waitForBytesWritten(0);
    m_process.closeWriteChannel();
}

void ProcessChannel::readLines()
{
    const QStringList lines = m_splitter.add(m_process.readAllStandardOutput());
    for (const QString &line : lines) {
        if (!line.isEmpty())
            m_lastLine = line;
        m_hasStarted = m_hasStarted || line == u"uciok";
        emit lineReceived(line);
    }
}

// Depending on the version of Android, the program does not start at all or ends with a message of the system.
bool ProcessChannel::isRefused() const
{
    return !m_hasStarted && !fitsMemoryPages(m_process.program(), m_pageSize);
}

void ProcessChannel::reportEnd(int exitCode, QProcess::ExitStatus status)
{
    const QString reason = status == QProcess::CrashExit
        ? m_process.errorString()
        : QStringLiteral("Exit code %1").arg(exitCode);
    emit closed({isRefused() ? EngineError::Code::NotForThisDevice : EngineError::Code::Crashed, reason + QStringLiteral(", last output: ") + m_lastLine});
}
