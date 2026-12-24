// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/archive.h"

#include "engine/update/tar_archive.h"
#include "engine/update/zip_archive.h"

#include <algorithm>

std::optional<UpdateError> extractFiles(QIODevice &archive, const QList<WantedFile> &files, const ArchiveLimits &limits,
                                        const std::atomic_bool &cancelled)
{
    return archive.peek(2) == "PK" ? extractFromZip(archive, files, limits, cancelled)
                                   : extractFromTarGz(archive, files, limits, cancelled);
}

UpdateError damaged(const QString &details)
{
    return {UpdateError::Code::DamagedArchive, details};
}

UpdateError unsafe(const QString &details)
{
    return {UpdateError::Code::UnsafeArchive, details};
}

bool isSafeName(const QString &name)
{
    // Windows also treats backslashes as separators, and a colon as the end of a drive or the start of a stream.
    if (name.isEmpty() || name.startsWith(u'/') || name.contains(u'\\') || name.contains(u':') || name.contains(QChar::Null))
        return false;
    return !name.split(u'/').contains(QStringLiteral(".."));
}

bool FileWriter::write(const char *data, qint64 size)
{
    if (error_)
        return false;
    // Never follows a link and never replaces a file.
    if (!file_.isOpen() && !file_.open(QIODevice::WriteOnly | QIODevice::NewOnly | QIODevice::Unbuffered))
        error_ = {UpdateError::Code::CannotWrite, file_.errorString()};
    else if (bytes_ + size > maxBytes_)
        error_ = {UpdateError::Code::TooLarge, file_.fileName()};
    else if (file_.write(data, size) != size)
        error_ = {UpdateError::Code::CannotWrite, file_.errorString()};
    bytes_ += size;
    return !error_;
}

std::optional<UpdateError> FileWriter::finish()
{
    if (!error_ && !file_.isOpen())
        error_ = damaged(QStringLiteral("Empty file"));
    file_.close();
    return error_;
}
