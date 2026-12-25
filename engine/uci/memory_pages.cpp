// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/uci/memory_pages.h"

#include <QFile>
#include <QtEndian>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

qint64 memoryPageSize()
{
#ifdef Q_OS_UNIX
    return ::sysconf(_SC_PAGESIZE);
#else
    return 4096;
#endif
}

bool fitsMemoryPages(const QString &program, qint64 pageSize)
{
    // Offsets of the 64-bit format ELF, little-endian as on all processors of phones and computers
    constexpr qsizetype kHeaderSize = 64;
    constexpr qsizetype kSegmentSize = 56;
    constexpr quint32 kLoaded = 1;
    QFile file(program);
    if (!file.open(QIODevice::ReadOnly))
        return true;
    const QByteArray header = file.read(kHeaderSize);
    if (header.size() < kHeaderSize || !header.startsWith("\x7f" "ELF\x02\x01"))
        return true;
    const auto offset = qFromLittleEndian<quint64>(header.constData() + 32);
    const auto size = qFromLittleEndian<quint16>(header.constData() + 54);
    const auto count = qFromLittleEndian<quint16>(header.constData() + 56);
    if (size != kSegmentSize || offset > quint64(file.size()) || !file.seek(qint64(offset)))
        return true;
    for (int i = 0; i < count; ++i) {
        const QByteArray segment = file.read(kSegmentSize);
        if (segment.size() < kSegmentSize)
            return true;
        const bool isLoaded = qFromLittleEndian<quint32>(segment.constData()) == kLoaded;
        if (isLoaded && qFromLittleEndian<quint64>(segment.constData() + 48) < quint64(pageSize))
            return false;
    }
    return true;
}
