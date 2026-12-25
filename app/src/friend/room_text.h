// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/result.h"
#include "core/rules/piece.h"
#include "room/participant/room_problem.h"
#include "room/protocol/message.h"
#include "room/rules/game_end.h"
#include "room/rules/time_control.h"

#include <QString>
#include <QStringList>

#include <optional>

// Everything that room/ reports, in words. Names come from strangers, so the texts have to be shown as plain text.

// Why the player is not in the room any more, and what to do. hasGame: a game was running. isPresentation: in a room
// for a presentation, where nobody plays.
QString roomProblemText(room::RoomProblem problem, bool hasGame, bool isPresentation = false);

// For example 10 min or 3 min + 2 s, or without a clock
QString timeControlText(const std::optional<room::TimeControl> &control);

// For example You have won
QString gameResultText(core::Result result, core::Color ownColor, const QString &friendName);
// Why the game is over
QString gameEndText(const room::GameEnd &end, core::Result result, core::Color ownColor, const QString &friendName);

// Who played the presented game, for example Morphy – Duke Karl
QString presentedPlayersText(const room::PresentationInfo &info);
// Its result and when it was played, for example 1-0 · 1858
QString presentedDetailsText(const room::PresentationInfo &info);

// What the fair play checks have shown, one sentence each. Accuses nobody.
QStringList fairPlayTexts(const room::FairPlayReport &report, core::Color ownColor, const QString &friendName);
