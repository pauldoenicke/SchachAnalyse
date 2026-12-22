// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/archive_month.h"
#include "sources/game_summary.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

struct ArchiveList {
    QString player; // Differs from the requested name after somebody was renamed.
    QList<ArchiveMonth> months; // newest first
};

struct ArchivedGame {
    GameSummary summary;
    QByteArray pgn;
};

struct MonthGames {
    QList<ArchivedGame> games; // newest first
    int unreadable = 0;
};

// All functions return nothing if the answer as a whole does not have the expected form.
std::optional<ArchiveList> parseArchiveList(const QByteArray &json, const QString &requestedPlayer);
std::optional<MonthGames> parseMonth(const QByteArray &json, const QString &player);
// Does the profile belong to a closed account?
std::optional<bool> parseIsClosed(const QByteArray &json);
