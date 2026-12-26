// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <QObject>

// How often and how long the app was not in front. That is all the fair play checks get to know, apart from the lock.
// The sleep of the device does not count, a closed laptop helps nobody.
class ForegroundWatch : public QObject
{
    Q_OBJECT

public:
    explicit ForegroundWatch(room::TimeSource &time, QObject *parent = nullptr);

    int timesInBackground() const { return times_; }
    // Including the time that is just passing
    room::milliseconds timeInBackground() const;

private:
    void setInFront(bool inFront);

    room::TimeSource &clock_;
    bool inFront_;
    int times_ = 0;
    room::milliseconds before_{0};
    room::milliseconds since_{0};
};
