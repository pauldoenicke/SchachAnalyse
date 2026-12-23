// SPDX-License-Identifier: GPL-3.0-or-later
#include "search/player_search.h"

#include "load/game_loader.h"
#include "load/source_error_text.h"
#include "sources/search/game_search.h"

#include <utility>

using State = GameSearch::State;

PlayerSearch::PlayerSearch(GameSearch *search, QObject *parent) : QObject(parent), search_(search), results_(search)
{
    connect(search, &GameSearch::changed, this, &PlayerSearch::remember);
    connect(search, &GameSearch::changed, this, &PlayerSearch::changed);
    connect(search, &GameSearch::playerChanged, this, [this] { newPlayer_ = true; });
    connect(search, &GameSearch::playerChanged, this, &PlayerSearch::changed);
    connect(search, &GameSearch::filterChanged, this, &PlayerSearch::changed);
}

PlayerSearch *PlayerSearch::create(QQmlEngine *engine, QJSEngine *)
{
    return new PlayerSearch(engine->singletonInstance<GameLoader *>("SchachAnalyse", "GameLoader")->source()->search());
}

QString PlayerSearch::player() const
{
    return search_->player();
}

bool PlayerSearch::isLoading() const
{
    return search_->state() == State::Loading;
}

bool PlayerSearch::canLoadMore() const
{
    const State state = search_->state();
    return state == State::Ready || state == State::Paused || (state == State::Failed && !isWrongName());
}

bool PlayerSearch::hasFailed() const
{
    return search_->state() == State::Failed;
}

bool PlayerSearch::isWrongName() const
{
    using enum SourceError::Code;
    const auto error = search_->error();
    return error && (error->code == InvalidUsername || error->code == PlayerNotFound || error->code == AccountClosed);
}

qreal PlayerSearch::progress() const
{
    const int total = search_->totalMonths();
    return total > 0 ? qreal(search_->searchedMonths()) / total : 0;
}

QString PlayerSearch::progressText() const
{
    const int total = search_->totalMonths();
    // Without a translation file there is only one plural form, so German needs its own singular.
    if (total == 1)
        return tr("%1 von 1 Monat durchsucht").arg(search_->searchedMonths());
    if (total > 1)
        return tr("%1 von %n Monaten durchsucht", nullptr, total).arg(search_->searchedMonths());
    return isLoading() ? tr("Archiv wird geöffnet …") : QString();
}

QString PlayerSearch::error() const
{
    const auto error = search_->error();
    return error ? sourceErrorText(*error) : QString();
}

QString PlayerSearch::notice() const
{
    QStringList lines;
    if (search_->isOffline())
        lines << tr("Chess.com ist nicht erreichbar. Du siehst gespeicherte Partien, neuere können fehlen.");
    if (search_->skippedMonths() > 0)
        lines << tr("Nicht lesbar und übersprungen, Monate: %1. Eine neue Suche versucht es noch einmal.").arg(search_->skippedMonths());
    if (search_->skippedGames() > 0)
        lines << tr("Nicht lesbar und übersprungen, Partien: %1").arg(search_->skippedGames());
    return lines.join(u'\n');
}

QString PlayerSearch::emptyTitle() const
{
    switch (search_->state()) {
    case State::Empty: return tr("Noch keine Suche");
    case State::Loading: return tr("Partien werden gesucht …");
    case State::Failed: return sourceErrorTitle(*search_->error());
    case State::Paused: return search_->searchedMonths() > 0 ? tr("Noch kein Treffer") : tr("Suche angehalten");
    case State::Ready:
    case State::Complete: break;
    }
    return filters().isEmpty() ? tr("Keine Partien") : tr("Keine Treffer");
}

QString PlayerSearch::emptyText() const
{
    switch (search_->state()) {
    case State::Empty: return tr("Gib den Benutzernamen eines Spielers auf Chess.com ein.");
    case State::Loading: return tr("Die neuesten Partien von %1 erscheinen gleich hier.").arg(player());
    case State::Failed: return error();
    case State::Paused: return search_->searchedMonths() > 0
            ? tr("In den neuesten Monaten passt keine Partie. Suche in den älteren weiter oder ändere die Filter.")
            : tr("Setze die Suche fort, wenn du so weit bist.");
    case State::Ready:
    case State::Complete: break;
    }
    return filters().isEmpty() ? tr("%1 hat auf Chess.com noch keine Partie beendet.").arg(player())
                               : tr("Keine Partie von %1 passt zu den Filtern. Lass einen Filter weg.").arg(player());
}

QStringList PlayerSearch::filters() const
{
    return filterTexts(search_->filter());
}

int PlayerSearch::filterCount() const
{
    return ::filterCount(search_->filter());
}

QString PlayerSearch::opponent() const
{
    return search_->filter().opponent;
}

void PlayerSearch::setOpponent(const QString &opponent)
{
    GameFilter filter = search_->filter();
    filter.opponent = opponent.trimmed();
    search_->setFilter(filter);
}

QVariantList PlayerSearch::quickFilters() const
{
    return ::quickFilters(search_->filter());
}

QStringList PlayerSearch::hiddenFilters() const
{
    return filterTexts(withoutQuickFilters(search_->filter()));
}

void PlayerSearch::toggleFilter(int group, int flag)
{
    GameFilter filter = search_->filter();
    ::toggleFilter(filter, group, flag);
    search_->setFilter(filter);
}

bool PlayerSearch::isLoadable(int row) const
{
    return row >= 0 && row < search_->rowCount() && search_->summary(row).isStandardChess();
}

void PlayerSearch::loadMore()
{
    search_->loadMore();
}

void PlayerSearch::cancel()
{
    search_->cancel();
}

void PlayerSearch::editFilter()
{
    draft_.setFilter(search_->filter());
}

bool PlayerSearch::applyFilter()
{
    const auto filter = draft_.readFilter();
    if (filter)
        search_->setFilter(*filter);
    return filter.has_value();
}

void PlayerSearch::clearFilter()
{
    search_->setFilter({});
}

void PlayerSearch::forgetPlayer(const QString &name)
{
    if (recent_.remove(name))
        emit recentPlayersChanged();
}

// Only names that exist. A mistyped one would be in the way later. Only once per search, so that a
// name that the user removes does not come back.
void PlayerSearch::remember()
{
    const bool exists = search_->state() == State::Complete || search_->totalMonths() > 0;
    if (!exists || !std::exchange(newPlayer_, false))
        return;
    if (recent_.add(player()))
        emit recentPlayersChanged();
}
