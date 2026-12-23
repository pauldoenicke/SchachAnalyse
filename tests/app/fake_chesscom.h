// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/game_source.h"
#include "tests/sources/fake_archive.h"

#include <QTemporaryDir>

// Settings that make the app talk to a local server with invented games instead of Chess.com
class FakeChessCom
{
public:
    FakeArchive archive;
    TestServer server{[this](const TestRequest &request) { return archive(request); }};

    GameSourceSettings settings() const
    {
        GameSourceSettings settings;
        settings.servers = {server.url(), server.url()};
        settings.http.retryDelay = std::chrono::milliseconds(1);
        settings.http.cacheFolder = cache_.path();
        return settings;
    }

    // One game per month back from May 2020
    void addMonths(int count, int gamesPerMonth = 1)
    {
        for (int month = 0; month < count; ++month) {
            for (int game = 0; game < gamesPerMonth; ++game) {
                archive.add({.id = 1'000'000 - month * 1000 - game,
                             .black = QStringLiteral("Opponent_%1_%2").arg(month).arg(game),
                             .end = QDateTime(QDate(2020, 5, 20).addMonths(-month), QTime(12, 0), QTimeZone::UTC).addSecs(-60 * game)});
            }
        }
    }

private:
    QTemporaryDir cache_;
};
