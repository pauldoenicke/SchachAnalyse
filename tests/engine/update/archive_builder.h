// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QtEndian>

// Builds archives, also ones that no usual program would build.
struct ArchiveEntry {
    QByteArray name;
    QByteArray content = {};
    char type = '0'; // as in tar: '1' and '2' are links, '3' is a device, '5' a folder
    QByteArray target = {}; // of a link
};

namespace archive_builder {

inline QByteArray deflated(const QByteArray &data)
{
    // Without the length that Qt adds and without header and checksum of zlib
    // Qt compresses nothing to nothing, but the format has a form for that.
    return data.isEmpty() ? QByteArray("\x03\0", 2) : qCompress(data).sliced(6).chopped(4);
}

inline quint32 crc32(const QByteArray &data)
{
    quint32 crc = 0xffffffff;
    for (const char byte : data) {
        crc ^= static_cast<unsigned char>(byte);
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (crc & 1 ? 0xedb88320 : 0);
    }
    return ~crc;
}

template<typename Number>
QByteArray bytes(Number number)
{
    QByteArray data(sizeof number, 0);
    qToLittleEndian(number, data.data());
    return data;
}

inline QByteArray octal(qint64 number, int digits)
{
    return QByteArray::number(number, 8).rightJustified(digits, '0');
}

} // namespace archive_builder

// After something in the headers was changed
inline void fixTarChecksums(QByteArray &archive)
{
    for (qsizetype at = 0; at + 512 <= archive.size(); at += 512) {
        if (archive.sliced(at + 257, 5) != "ustar")
            continue;
        archive.replace(at + 148, 8, "        ");
        int sum = 0;
        for (qsizetype i = at; i < at + 512; ++i)
            sum += static_cast<unsigned char>(archive[i]);
        archive.replace(at + 148, 8, archive_builder::octal(sum, 6) + QByteArray("\0 ", 2));
    }
}

inline QByteArray gzip(const QByteArray &data)
{
    using namespace archive_builder;
    return QByteArray::fromHex("1f8b0808000000000003") + QByteArray("name\0", 5) + deflated(data) + bytes(crc32(data))
        + bytes(static_cast<quint32>(data.size()));
}

inline QByteArray tar(const QList<ArchiveEntry> &entries)
{
    using namespace archive_builder;
    QByteArray archive;
    for (const ArchiveEntry &entry : entries) {
        QByteArray header(512, 0);
        const auto put = [&header](int at, const QByteArray &text) { header.replace(at, text.size(), text); };
        put(0, entry.name.first(qMin<qsizetype>(100, entry.name.size())));
        put(100, "0000755");
        put(124, octal(entry.content.size(), 11));
        put(136, "00000000000");
        put(156, QByteArray(1, entry.type));
        put(157, entry.target);
        put(257, "ustar  "); // the variant of GNU, as in the real archives
        fixTarChecksums(header);
        archive += header + entry.content + QByteArray((512 - entry.content.size() % 512) % 512, 0);
    }
    return archive + QByteArray(1024, 0);
}

inline QByteArray tarGz(const QList<ArchiveEntry> &entries)
{
    return gzip(tar(entries));
}

inline QByteArray zip(const QList<ArchiveEntry> &entries)
{
    using namespace archive_builder;
    QByteArray files;
    QByteArray directory;
    for (const ArchiveEntry &entry : entries) {
        const QByteArray content = entry.type == '2' ? entry.target : entry.content;
        const QByteArray packed = deflated(content);
        const quint32 mode = entry.type == '2' ? 0120777 : entry.type == '5' ? 0040755 : entry.type == '3' ? 0020644 : 0100755;
        const QByteArray common = bytes<quint16>(20) + bytes<quint16>(0) + bytes<quint16>(8) + bytes<quint32>(0) + bytes(crc32(content))
            + bytes(static_cast<quint32>(packed.size())) + bytes(static_cast<quint32>(content.size()))
            + bytes(static_cast<quint16>(entry.name.size())) + bytes<quint16>(0);
        directory += QByteArray("PK\x01\x02") + bytes<quint16>(0x031e) + common + bytes<quint16>(0) + bytes<quint16>(0) + bytes<quint16>(0)
            + bytes<quint32>(mode << 16) + bytes(static_cast<quint32>(files.size())) + entry.name;
        files += QByteArray("PK\x03\x04") + common + entry.name + packed;
    }
    const auto count = bytes(static_cast<quint16>(entries.size()));
    return files + directory + QByteArray("PK\x05\x06") + bytes<quint32>(0) + count + count + bytes(static_cast<quint32>(directory.size()))
        + bytes(static_cast<quint32>(files.size())) + bytes<quint16>(0);
}
