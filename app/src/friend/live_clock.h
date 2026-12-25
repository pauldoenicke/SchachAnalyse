// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/time/time_source.h"

#include <QQmlEngine>
#include <QString>

// Clock of one player in a game against a friend, as the row next to the board shows it.
class LiveClock
{
    Q_GADGET
    QML_VALUE_TYPE(liveClock)
    Q_PROPERTY(QString text MEMBER text FINAL)
    Q_PROPERTY(bool running MEMBER running FINAL)
    // Little time is left.
    Q_PROPERTY(bool low MEMBER low FINAL)

public:
    QString text; // empty without a clock
    bool running = false;
    bool low = false;

    bool operator==(const LiveClock &) const = default;
};

LiveClock liveClock(room::milliseconds left, bool running);
