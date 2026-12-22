// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/game_summary.h"

#include <QDate>
#include <QMetaType>
#include <QString>

// Empty values do not restrict anything. The numbers combine flags from GameSummary.
struct GameFilter {
    Q_GADGET
    Q_PROPERTY(QString opponent MEMBER opponent)
    Q_PROPERTY(int outcomes MEMBER outcomes)
    Q_PROPERTY(int colors MEMBER colors)
    Q_PROPERTY(int timeClasses MEMBER timeClasses)
    Q_PROPERTY(int ratings MEMBER ratings)
    Q_PROPERTY(QDate from MEMBER from)
    Q_PROPERTY(QDate to MEMBER to)

public:
    QString opponent = {}; // part of the name, in any case
    int outcomes = 0;
    int colors = 0;
    int timeClasses = 0;
    int ratings = 0;
    QDate from = {}; // both inclusive, in local time
    QDate to = {};

    bool operator==(const GameFilter &) const = default;
    bool accepts(const GameSummary &game) const;
};
