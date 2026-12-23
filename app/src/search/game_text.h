// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/game_summary.h"

#include <QDate>
#include <QString>

// Texts about a game in the results of the search and in the filter
QString outcomeText(GameSummary::Outcome outcome);
QString reasonText(GameSummary::Reason reason); // empty if unknown
QString colorText(GameSummary::Color color);
QString timeClassText(GameSummary::TimeClass timeClass); // empty if unknown
QString ratingText(GameSummary::Rating rating);
// Kind and length, for example "Blitz 3+2"
QString timeControlText(const GameSummary &game);
QString accuracyText(const GameSummary &game); // empty if Chess.com has not analyzed the game
QString variantText(const QString &variant);

QString dateText(const QDate &date);
// Reads what somebody typed. Invalid if it is not a date.
QDate readDate(const QString &text);
