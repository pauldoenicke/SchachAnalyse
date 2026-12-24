// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QLockFile>

// Lets every window of the app know that one of them plays against a friend. Each window is a program of its own,
// so they share a lock file. The system tells whether its owner is still there, so nothing stays locked after a crash.
class RunningGame
{
public:
    RunningGame();

    // About the game in this window
    void setRunning(bool running);
    // In any window, including this one
    static bool exists();

private:
    QLockFile lock_;
};
