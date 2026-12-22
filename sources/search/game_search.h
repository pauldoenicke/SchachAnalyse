// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/chesscom_api.h"
#include "sources/search/game_filter.h"

#include <QAbstractListModel>

#include <optional>
#include <vector>

// The games of one player on Chess.com, newest first, as a list for the user interface. Older months
// are loaded when the list needs them, never all at once. Names come from strangers, so show them as
// plain text.
class GameSearch : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString player READ player NOTIFY playerChanged)
    Q_PROPERTY(GameFilter filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(int searchedMonths READ searchedMonths NOTIFY changed)
    Q_PROPERTY(int totalMonths READ totalMonths NOTIFY changed)
    Q_PROPERTY(int skippedMonths READ skippedMonths NOTIFY changed)
    Q_PROPERTY(int skippedGames READ skippedGames NOTIFY changed)
    Q_PROPERTY(bool offline READ isOffline NOTIFY changed)

public:
    enum class State {
        Empty, // no player yet
        Loading,
        Ready, // The list loads more by itself when the user scrolls to the end.
        Paused, // Many months without enough matches, or canceled. loadMore() continues.
        Complete, // All months within the filter are loaded.
        Failed, // error() gives the reason, loadMore() tries again.
    };
    Q_ENUM(State)

    enum Role {
        OpponentRole = Qt::UserRole + 1,
        ColorRole, // GameSummary::Color of the player
        OutcomeRole, // GameSummary::Outcome for the player
        ReasonRole, // GameSummary::Reason
        PlayerRatingRole, // 0 if unknown
        OpponentRatingRole,
        PlayerAccuracyRole, // undefined if Chess.com has not analyzed the game
        OpponentAccuracyRole,
        TimeClassRole, // GameSummary::TimeClass
        BaseSecondsRole,
        IncrementSecondsRole,
        SecondsPerMoveRole, // only daily games
        RatedRole,
        EndTimeRole,
        LinkRole,
        VariantRole, // empty for standard chess, all other games cannot be opened
    };
    Q_ENUM(Role)

    explicit GameSearch(ChessComApi &api, QObject *parent = nullptr);
    ~GameSearch() override;

    // Replaces the previous player. The filter stays.
    Q_INVOKABLE void search(const QString &player);
    Q_INVOKABLE void loadMore();
    // Keeps what is already loaded.
    Q_INVOKABLE void cancel();

    void setFilter(const GameFilter &filter);
    GameFilter filter() const { return m_filter; }

    QString player() const { return m_player; }
    State state() const { return m_state; }
    // Reason for Failed
    std::optional<SourceError> error() const { return m_error; }
    // Progress, both only within the dates of the filter
    int searchedMonths() const;
    int totalMonths() const;
    // Months and games with unusable data
    int skippedMonths() const { return m_skippedMonths; }
    int skippedGames() const { return m_skippedGames; }
    // At least one answer is an old one from the cache, because Chess.com could not be reached.
    bool isOffline() const { return m_offline; }

    // GameSource::openSearchResult() opens the game.
    const GameSummary &summary(int row) const;
    ArchiveMonth month(int row) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

signals:
    void playerChanged();
    void filterChanged();
    void changed();

private:
    struct Month {
        ArchiveMonth month;
        bool loaded = false;
        QList<GameSummary> games = {};
    };

    // Position in m_months and in the games of that month
    struct Row {
        std::size_t month;
        qsizetype game;
    };

    void loadNextStep();
    void requestArchives();
    void addArchives(const ApiResult<ArchiveList> &result);
    void checkClosed();
    void continueLoading();
    void addMonth(std::size_t index, const ApiResult<MonthGames> &result);
    void appendRows();
    bool isWanted(const Month &month) const;
    void setState(State state);
    void fail(const SourceError &error);
    // Ends the current step. Receivers of signals can call everything, so after each signal in the
    // middle of a step, a changed m_step tells that something else has replaced it.
    void beginStep(State state);

    ChessComApi &m_api;
    ChessComApi::RequestId m_request = 0;
    quint64 m_step = 0;
    QString m_player;
    GameFilter m_filter;
    State m_state = State::Empty;
    std::optional<SourceError> m_error;
    bool m_archivesKnown = false;
    std::vector<Month> m_months; // newest first
    // Matching games of the months before m_nextMonth. All of these are loaded or outside the dates,
    // so that rows are only ever added at the end.
    std::vector<Row> m_rows;
    std::size_t m_nextMonth = 0;
    std::size_t m_targetRows = 0;
    int m_remainingRequests = 0;
    int m_skippedMonths = 0;
    int m_skippedGames = 0;
    bool m_offline = false;
};
