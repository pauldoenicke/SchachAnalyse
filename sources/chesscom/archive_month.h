// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDate>

#include <compare>

// Chess.com sorts games into months by the time they ended, in Pacific time.
struct ArchiveMonth {
    int year = 0;
    int month = 0; // from 1

    auto operator<=>(const ArchiveMonth &) const = default;

    static ArchiveMonth of(const QDate &date) { return {date.year(), date.month()}; }
    QDate firstDay() const { return QDate(year, month, 1); }
    QDate lastDay() const { return firstDay().addMonths(1).addDays(-1); }
};
