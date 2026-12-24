// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/folder_removal.h"

#include <QDir>
#include <QFileInfo>

bool removeWithoutFollowing(const QString &path)
{
    const QFileInfo info(path);
    // Windows deletes links to folders like folders. That never touches what they lead to.
    if (!info.isDir() || info.isSymLink() || info.isJunction())
        return QFile::remove(path) || QDir().rmdir(path);
    const QFileInfoList entries =
        QDir(path).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const QFileInfo &entry : entries)
        removeWithoutFollowing(entry.filePath());
    return QDir().rmdir(path);
}
