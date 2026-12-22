// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/chesscom_api.h"
#include "sources/loaded_game.h"

#include <QObject>

#include <deque>
#include <optional>

// Finds the game behind a link. The public API cannot be asked for a single game, so the game has to
// be found in the monthly archive of a player.
class GameFinder : public QObject
{
    Q_OBJECT

public:
    explicit GameFinder(ChessComApi &api, QObject *parent = nullptr);
    ~GameFinder() override;

    // Ends with exactly one signal, unless cancel() or another call comes first.
    void find(const GameLink &link);
    // Without the unofficial request, which would name players and date.
    void findWithPlayer(const GameLink &link, const QString &player);
    // For a game that is known to be in this archive
    void open(const GameLink &link, const QString &player, ArchiveMonth month);
    void cancel();

signals:
    void found(const LoadResult &result);
    void failed(const SourceError &error);
    // Continue with findWithPlayer().
    void usernameNeeded();

private:
    struct Place {
        QString player;
        ArchiveMonth month;
    };

    void useGameInfo(const ApiResult<GameInfo> &result);
    void searchPlaces();

    void useArchives(const ApiResult<ArchiveList> &result);
    void searchMonths();
    void requestMonth(qsizetype index);
    void useMonth(qsizetype index, const ApiResult<MonthGames> &result);

    bool reportIfContained(const MonthGames &month);
    void fail(const SourceError &error);

    ChessComApi &m_api;
    ChessComApi::RequestId m_request = 0;
    GameLink m_link;

    // With players and date: the archives that can contain the game
    std::deque<Place> m_places;
    QDateTime m_endTime;

    // With only a player: A bisection of [m_first, m_last) looks for the first month that can contain
    // the game. From there on, the months are searched one after another. The bisection is only
    // possible for the numbers of live games, which increase from month to month.
    QString m_player;
    QList<ArchiveMonth> m_months;
    qsizetype m_first = 0;
    qsizetype m_last = 0;
    qsizetype m_middle = 0;
    int m_remainingRequests = 0;

    bool canBisect() const { return m_link.kind == GameLink::Kind::Live && !m_link.hasUuid(); }
};
