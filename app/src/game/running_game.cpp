// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/running_game.h"

#include <QDir>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>

namespace {

QString folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/running-games");
}

// Whether the owner of the file is still there, on this computer. Removes what a crash has left behind.
bool isHeld(const QString &path)
{
    QLockFile lock(path);
    qint64 process = 0;
    QString host;
    QString program;
    // A game may take hours, but a file without an owner is only being written or damaged.
    const bool hasOwner = lock.getLockInfo(&process, &host, &program) && process > 0;
    // In a folder shared by several computers, nobody can tell whether the other one has crashed.
    if (hasOwner && host != QSysInfo::machineHostName())
        return false;
    lock.setStaleLockTime(hasOwner ? 0 : 2000);
    return !lock.tryLock(0) && lock.error() == QLockFile::LockFailedError;
}

} // namespace

RunningGame::RunningGame() : lock_(folder() + u'/' + QUuid::createUuid().toString(QUuid::Id128) + QStringLiteral(".lock"))
{
    lock_.setStaleLockTime(0);
}

bool RunningGame::setRunning(bool running)
{
    if (!running) {
        lock_.unlock();
        return true;
    }
    return lock_.isLocked() || (QDir().mkpath(folder()) && lock_.tryLock(100));
}

bool RunningGame::exists()
{
    const QDir locks(folder(), QStringLiteral("*.lock"), QDir::NoSort, QDir::Files);
    bool held = false;
    for (const QString &name : locks.entryList())
        held = isHeld(locks.filePath(name)) || held;
    return held;
}
