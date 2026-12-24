// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/zip_archive.h"

#include <QScopeGuard>
#include <QSet>

#include <miniz.h>

#include <algorithm>

namespace {

constexpr quint32 kMaxEntries = 10'000;

size_t readArchive(void *archive, mz_uint64 offset, void *data, size_t size)
{
    auto *device = static_cast<QIODevice *>(archive);
    if (!device->seek(static_cast<qint64>(offset)))
        return 0;
    return static_cast<size_t>(std::max<qint64>(0, device->read(static_cast<char *>(data), static_cast<qint64>(size))));
}

struct Output {
    FileWriter writer;
    const std::atomic_bool &cancelled;
};

size_t writeFile(void *output, mz_uint64, const void *data, size_t size)
{
    auto *target = static_cast<Output *>(output);
    return !target->cancelled && target->writer.write(static_cast<const char *>(data), static_cast<qint64>(size)) ? size : 0;
}

// Unix stores the type of the file in the upper half, all others leave it at 0.
bool isFileOrFolder(quint32 attributes)
{
    const quint32 type = (attributes >> 16) & 0170000;
    return type == 0 || type == 0100000 || type == 0040000;
}

} // namespace

std::optional<UpdateError> extractFromZip(QIODevice &archive, const QList<WantedFile> &files, const ArchiveLimits &limits,
                                          const std::atomic_bool &cancelled)
{
    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    zip.m_pRead = readArchive;
    zip.m_pIO_opaque = &archive;
    if (!mz_zip_reader_init(&zip, static_cast<mz_uint64>(archive.size()), 0))
        return damaged(QString::fromLatin1(mz_zip_get_error_string(mz_zip_get_last_error(&zip))));
    const auto end = qScopeGuard([&zip] { mz_zip_reader_end(&zip); });

    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    if (count > kMaxEntries)
        return damaged(QStringLiteral("Too many entries"));
    // First check everything, then write.
    QList<std::pair<mz_uint, WantedFile>> found;
    quint64 total = 0;
    for (mz_uint index = 0; index < count; ++index) {
        mz_zip_archive_file_stat entry;
        if (!mz_zip_reader_file_stat(&zip, index, &entry))
            return damaged(QString::fromLatin1(mz_zip_get_error_string(mz_zip_get_last_error(&zip))));
        const QString name = QString::fromUtf8(entry.m_filename);
        // A longer name arrives cut off.
        if (!isSafeName(name) || !isFileOrFolder(entry.m_external_attr) || qstrlen(entry.m_filename) + 1 >= sizeof entry.m_filename)
            return unsafe(name);
        total += entry.m_uncomp_size;
        if (entry.m_uncomp_size > static_cast<quint64>(limits.totalBytes) || total > static_cast<quint64>(limits.totalBytes))
            return UpdateError{UpdateError::Code::TooLarge, QStringLiteral("Contents of the archive")};
        const auto wanted = std::ranges::find(files, name, &WantedFile::name);
        if (wanted == files.end())
            continue;
        if (std::ranges::any_of(found, [&](const auto &earlier) { return earlier.second.name == name; }))
            return unsafe(QStringLiteral("Twice in the archive: ") + name);
        found.append({index, *wanted});
    }
    if (found.size() != files.size())
        return damaged(QStringLiteral("The expected files are missing"));

    for (const auto &[index, file] : std::as_const(found)) {
        Output output{FileWriter(file.path, limits.fileBytes), cancelled};
        const bool complete = mz_zip_reader_extract_to_callback(&zip, index, writeFile, &output, 0);
        if (const std::optional<UpdateError> error = output.writer.finish())
            return error;
        if (!complete)
            return damaged(QString::fromLatin1(mz_zip_get_error_string(mz_zip_get_last_error(&zip))));
    }
    return std::nullopt;
}
