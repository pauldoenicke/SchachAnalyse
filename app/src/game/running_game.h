// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLockFile>
#include <QString>

// Lets every window of the app know that one of them plays against a friend. Each window is a program of its own and
// has its own lock file meanwhile. The system tells whether the owner is still there, so nothing stays locked after a
// crash. Only one window may play at a time, FriendGameLock takes care of that.
class RunningGame
{
public:
    // folder is shared by all windows that have to know about each other.
    explicit RunningGame(const QString &folder = defaultFolder());

    static QString defaultFolder();

    // About the game in this window. Returns false if the others cannot be told.
    bool setRunning(bool running);
    // In any window, including this one
    static bool exists(const QString &folder = defaultFolder());
    // In another window
    bool existsElsewhere() const;

private:
    QString folder_;
    QLockFile lock_;
};
