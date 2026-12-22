// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

#include <optional>

// What is needed to find a game in the archives
struct GameInfo {
    bool finished = false;
    QString variant; // empty for standard chess
    QDateTime endTime;
    QString white;
    QString black;
};

std::optional<GameInfo> parseGameInfo(const QByteArray &json);
