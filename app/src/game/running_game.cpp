// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/running_game.h"

#include <QDir>
#include <QStandardPaths>

namespace {

QString folder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
}

QString lockPath()
{
    return folder() + QStringLiteral("/running-game.lock");
}

} // namespace

RunningGame::RunningGame() : lock_(lockPath())
{
    // A game may take hours.
    lock_.setStaleLockTime(0);
}

void RunningGame::setRunning(bool running)
{
    if (!running) {
        lock_.unlock();
        return;
    }
    QDir().mkpath(folder());
    // Another window may just be looking.
    lock_.tryLock(500);
}

bool RunningGame::exists()
{
    QLockFile lock(lockPath());
    lock.setStaleLockTime(0);
    return !lock.tryLock(0) && lock.error() == QLockFile::LockFailedError;
}
