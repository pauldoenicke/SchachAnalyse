// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/engine_provider.h"
#include "friend/direct/direct_rooms.h"
#include "sources/game_source.h"

#include <QStringList>

class QQmlApplicationEngine;

// Sets name, version and ID of the running application.
void setApplicationInfo();

// rooms decides how the apps of two friends find each other. This is the only place to change for another way.
void loadWindow(QQmlApplicationEngine &engine, const GameSourceSettings &sources = defaultGameSourceSettings(),
                const EngineProvider &engines = {}, const RoomWays &rooms = directRooms());

// Opens the file that the app was started with, for example by a double click. The first argument is the program.
void openArguments(QQmlApplicationEngine &engine, const QStringList &arguments);
