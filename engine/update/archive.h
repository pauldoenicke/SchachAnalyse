// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/update_error.h"

#include <QFile>
#include <QList>
#include <QString>

#include <atomic>
#include <optional>

// A file that is taken out of an archive. Everything else in it is only checked and never written.
struct WantedFile {
    QString name; // in the archive, with "/" between folders
    QString path; // where it goes, must not exist yet
};

struct ArchiveLimits {
    qint64 fileBytes; // of a wanted file
    qint64 totalBytes; // of everything in the archive, in tar with its headers
};

// Unpacks the wanted files. An archive with links, devices or paths that lead outside is refused as a whole, because
// nobody who builds a release does that. An error leaves incomplete files behind. "cancelled" may be set by another
// thread, the result does not matter then.
std::optional<UpdateError> extractFiles(QIODevice &archive, const QList<WantedFile> &files, const ArchiveLimits &limits,
                                        const std::atomic_bool &cancelled);

// Only for the two formats:

UpdateError damaged(const QString &details);
UpdateError unsafe(const QString &details);

// Whether the name stays inside the folder that the archive is unpacked to, on every system.
bool isSafeName(const QString &name);

// Writes one wanted file. The name is known beforehand, so nothing in the archive decides about the path.
class FileWriter
{
public:
    FileWriter(const QString &path, qint64 maxBytes) : file_(path), maxBytes_(maxBytes) {}

    bool write(const char *data, qint64 size);
    // Also reports what write() could not do. The content is on the disk afterwards, not only in the memory of the
    // system, so that no power failure leaves an incomplete file behind.
    std::optional<UpdateError> finish();

private:
    QFile file_;
    const qint64 maxBytes_;
    qint64 bytes_ = 0;
    std::optional<UpdateError> error_;
};
