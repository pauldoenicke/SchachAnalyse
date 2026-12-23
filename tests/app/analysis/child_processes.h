// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>

// Number of running programs that this test has started. They are found by their parent and not by their name,
// because other programs on the computer may use Stockfish, too. Only Linux shows them as files, elsewhere it is -1.
inline int childProcesses()
{
#ifdef Q_OS_LINUX
    int count = 0;
    for (const QString &id : QDir(QStringLiteral("/proc")).entryList(QDir::Dirs)) {
        QFile file(QStringLiteral("/proc/%1/stat").arg(id));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        // "123 (name) S 100 …": state and parent follow the name, which may contain anything.
        const QByteArray content = file.readAll();
        const QList<QByteArray> fields = content.sliced(content.lastIndexOf(')') + 1).simplified().split(' ');
        count += fields.size() > 1 && fields.at(0) != "Z" && fields.at(1).toLongLong() == QCoreApplication::applicationPid();
    }
    return count;
#else
    return -1;
#endif
}
