// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLockFile>

// Lets every window of the app know that one of them plays against a friend. Each window is a program of its own and
// has its own lock file meanwhile. The system tells whether the owner is still there, so nothing stays locked after a
// crash. Only one window may play at a time: look at exists() before a game begins.
class RunningGame
{
public:
    RunningGame();

    // About the game in this window. Returns false if the others cannot be told.
    bool setRunning(bool running);
    // In any window, including this one
    static bool exists();

private:
    QLockFile lock_;
};
