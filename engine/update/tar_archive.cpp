// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/tar_archive.h"

#include "engine/update/gzip_reader.h"

#include <QSet>

#include <algorithm>
#include <array>

namespace {

constexpr qint64 kBlock = 512;
constexpr qint64 kBlocksAtOnce = 128;
constexpr qint64 kMaxExtension = 64 * 1024;

using Header = std::array<char, kBlock>;

// Text that ends with a zero byte or at the end of its field
QByteArray field(const Header &header, qsizetype start, qsizetype length)
{
    const char *text = header.data() + start;
    return QByteArray(text, static_cast<qsizetype>(std::find(text, text + length, '\0') - text));
}

// Octal digits. -1 for anything else, such as the binary form for more than 8 GB.
qint64 number(const Header &header, qsizetype start, qsizetype length)
{
    const QByteArray text = field(header, start, length).trimmed();
    bool ok = false;
    const qint64 value = text.toLongLong(&ok, 8);
    return ok && value >= 0 ? value : -1;
}

bool hasRightChecksum(const Header &header)
{
    qint64 sum = 0;
    for (qsizetype i = 0; i < kBlock; ++i)
        sum += i >= 148 && i < 156 ? ' ' : static_cast<unsigned char>(header[i]);
    return number(header, 148, 8) == sum;
}

QString nameOf(const Header &header)
{
    const QByteArray name = field(header, 0, 100);
    // The variant of GNU uses the field for something else.
    const QByteArray folder = field(header, 257, 6) == "ustar" ? field(header, 345, 155) : QByteArray();
    return QString::fromUtf8(folder.isEmpty() ? name : folder + '/' + name);
}

// Records of the form "<length> <key>=<value>\n". Only the path matters, everything that changes how the next entry
// is read is refused.
std::optional<UpdateError> readRecords(const QByteArray &data, QString &path)
{
    for (qsizetype at = 0; at < data.size();) {
        const qsizetype space = data.indexOf(' ', at);
        const qsizetype length = space < 0 ? 0 : data.sliced(at, space - at).toLongLong();
        // At least the space and the end of the line follow, so every round gets further.
        if (space < 0 || length <= space - at + 1 || length > data.size() - at)
            return damaged(QStringLiteral("Wrong length in an extended header"));
        const QByteArray record = data.sliced(space + 1, length - (space - at) - 2);
        const QByteArray key = record.first(qMax<qsizetype>(0, record.indexOf('=')));
        if (key == "path")
            path = QString::fromUtf8(record.sliced(key.size() + 1));
        else if (key == "size" || key == "linkpath" || key.startsWith("GNU.sparse"))
            return unsafe(QString::fromLatin1(key));
        at += length;
    }
    return std::nullopt;
}

} // namespace

std::optional<UpdateError> extractFromTarGz(QIODevice &archive, const QList<WantedFile> &files, const ArchiveLimits &limits,
                                            const std::atomic_bool &cancelled)
{
    GzipReader reader(archive);
    QSet<QString> found;
    QString longName; // of the next entry
    qint64 total = 0;
    QByteArray buffer(kBlocksAtOnce * kBlock, Qt::Uninitialized);

    while (true) {
        Header header;
        if (cancelled)
            return damaged(QStringLiteral("Cancelled"));
        if (!reader.read(header.data(), kBlock))
            return damaged(QStringLiteral("The archive ends too early"));
        if (std::ranges::all_of(header, [](char byte) { return byte == 0; }))
            break;
        const qint64 size = number(header, 124, 12);
        if (!hasRightChecksum(header) || size < 0)
            return damaged(QStringLiteral("Not a header"));
        total += kBlock + size; // Empty entries take time as well.
        if (size > limits.totalBytes || total > limits.totalBytes)
            return UpdateError{UpdateError::Code::TooLarge, QStringLiteral("Contents of the archive")};

        const char type = header[156];
        const bool extension = type == 'x' || type == 'g' || type == 'L';
        QString name = longName.isEmpty() ? nameOf(header) : longName;
        if (name.startsWith(QStringLiteral("./")) && name.size() > 2)
            name.remove(0, 2);
        const bool folder = type == '5' || name.endsWith(u'/');
        const bool file = (type == '0' || type == '\0') && !folder;
        if (!extension && !folder && !file)
            return unsafe(QStringLiteral("Entry of type %1: %2").arg(QLatin1Char(type)).arg(name));
        if (!extension && !isSafeName(name))
            return unsafe(name);
        if (extension && size > kMaxExtension)
            return damaged(QStringLiteral("Extended header is too long"));

        const auto wanted = std::ranges::find_if(files, [&](const WantedFile &candidate) { return file && candidate.name == name; });
        std::optional<FileWriter> writer;
        if (wanted != files.end()) {
            if (found.contains(name))
                return unsafe(QStringLiteral("Twice in the archive: ") + name);
            found.insert(name);
            writer.emplace(wanted->path, limits.fileBytes);
        }
        QByteArray content; // of an extended header
        // Entries are padded to whole blocks.
        for (qint64 left = size; left > 0;) {
            if (cancelled)
                return damaged(QStringLiteral("Cancelled"));
            const qint64 blocks = std::min<qint64>(buffer.size(), (left + kBlock - 1) / kBlock * kBlock);
            if (!reader.read(buffer.data(), blocks))
                return damaged(QStringLiteral("The archive ends too early"));
            const qint64 bytes = std::min(left, blocks);
            if (extension)
                content.append(buffer.constData(), bytes);
            if (writer && !writer->write(buffer.constData(), bytes))
                return writer->finish();
            left -= bytes;
        }
        if (writer) {
            if (const std::optional<UpdateError> error = writer->finish())
                return error;
        }
        if (!extension)
            longName.clear();
        else if (type == 'L')
            longName = QString::fromUtf8(content.first(content.indexOf('\0') < 0 ? content.size() : content.indexOf('\0')));
        else if (const std::optional<UpdateError> error = readRecords(content, longName))
            return error;
        if (type == 'g' && !longName.isEmpty())
            return unsafe(QStringLiteral("One path for all entries"));
    }
    if (found.size() != files.size())
        return damaged(QStringLiteral("The expected files are missing"));
    return std::nullopt;
}
