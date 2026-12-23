// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "search/filter_draft.h"
#include "search/recent_players.h"
#include "search/search_results.h"

#include <QObject>
#include <QQmlEngine>

class GameLoader;
class GameSearch;

// The search for the games of a player as the user interface shows it: results, progress, messages,
// filter and the names searched last. GameLoader starts a search and opens its results.
class PlayerSearch : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString player READ player NOTIFY changed FINAL)
    Q_PROPERTY(SearchResults *results READ results CONSTANT FINAL)

    Q_PROPERTY(bool loading READ isLoading NOTIFY changed FINAL)
    // loadMore() has something to do.
    Q_PROPERTY(bool canLoadMore READ canLoadMore NOTIFY changed FINAL)
    Q_PROPERTY(bool failed READ hasFailed NOTIFY changed FINAL)
    // Another try can only help with a different name.
    Q_PROPERTY(bool wrongName READ isWrongName NOTIFY changed FINAL)
    Q_PROPERTY(qreal progress READ progress NOTIFY changed FINAL)
    Q_PROPERTY(QString progressText READ progressText NOTIFY changed FINAL)
    // Reason for failed
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    // What the list lacks, for example without a connection
    Q_PROPERTY(QString notice READ notice NOTIFY changed FINAL)
    // Explains an empty list
    Q_PROPERTY(QString emptyTitle READ emptyTitle NOTIFY changed FINAL)
    Q_PROPERTY(QString emptyText READ emptyText NOTIFY changed FINAL)

    Q_PROPERTY(FilterDraft *draft READ draft CONSTANT FINAL)
    // Restrictions of the filter in words, empty without a filter
    Q_PROPERTY(QStringList filters READ filters NOTIFY changed FINAL)
    Q_PROPERTY(int filterCount READ filterCount NOTIFY changed FINAL)
    // The filters above the list. They take effect at once.
    Q_PROPERTY(QString opponent READ opponent WRITE setOpponent NOTIFY changed FINAL)
    Q_PROPERTY(QVariantList quickFilters READ quickFilters NOTIFY changed FINAL)
    // Restrictions in words that are only visible in the sheet with all filters
    Q_PROPERTY(QStringList hiddenFilters READ hiddenFilters NOTIFY changed FINAL)
    Q_PROPERTY(QStringList recentPlayers READ recentPlayers NOTIFY recentPlayersChanged FINAL)

public:
    explicit PlayerSearch(GameSearch *search, QObject *parent = nullptr);
    static PlayerSearch *create(QQmlEngine *engine, QJSEngine *);

    QString player() const;
    SearchResults *results() { return &results_; }
    bool isLoading() const;
    bool canLoadMore() const;
    bool hasFailed() const;
    bool isWrongName() const;
    qreal progress() const;
    QString progressText() const;
    QString error() const;
    QString notice() const;
    QString emptyTitle() const;
    QString emptyText() const;
    FilterDraft *draft() { return &draft_; }
    QStringList filters() const;
    int filterCount() const;
    QString opponent() const;
    void setOpponent(const QString &opponent);
    QVariantList quickFilters() const;
    QStringList hiddenFilters() const;
    QStringList recentPlayers() const { return recent_.names(); }

    // Only standard chess
    Q_INVOKABLE bool isLoadable(int row) const;
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void cancel();
    // group and flag come from quickFilters.
    Q_INVOKABLE void toggleFilter(int group, int flag);
    // Fills the draft with the filter in use.
    Q_INVOKABLE void editFilter();
    // Returns false if the draft is not usable.
    Q_INVOKABLE bool applyFilter();
    Q_INVOKABLE void clearFilter();
    Q_INVOKABLE void forgetPlayer(const QString &name);

signals:
    void changed();
    void recentPlayersChanged();

private:
    void remember();

    GameSearch *search_;
    SearchResults results_;
    FilterDraft draft_;
    RecentPlayers recent_;
    bool newPlayer_ = false; // not in recent_ yet
};
