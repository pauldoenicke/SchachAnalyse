// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/search/game_search.h"

#include "sources/input/username.h"

#include <algorithm>
#include <utility>

namespace {

constexpr std::size_t rowsPerStep = 50;
// A rare filter must not download the whole history without being asked.
constexpr int requestsPerStep = 12;

QVariant toVariant(const std::optional<double> &value)
{
    return value ? QVariant(*value) : QVariant();
}

} // namespace

GameSearch::GameSearch(ChessComApi &api, QObject *parent) : QAbstractListModel(parent), m_api(api) { }

GameSearch::~GameSearch()
{
    m_api.cancel(m_request);
}

void GameSearch::search(const QString &player)
{
    beginStep(State::Loading);
    const quint64 step = m_step;
    beginResetModel();
    m_rows.clear();
    m_months.clear();
    m_nextMonth = 0;
    m_player = player.trimmed();
    m_archivesKnown = false;
    m_error.reset();
    m_skippedMonths = 0;
    m_skippedGames = 0;
    m_offline = false;
    endResetModel();
    if (m_step == step)
        emit playerChanged();
    if (m_step != step)
        return;
    if (isUsername(m_player))
        loadNextStep();
    else
        fail({SourceError::Code::InvalidUsername});
}

void GameSearch::loadMore()
{
    if (m_state != State::Loading && isUsername(m_player))
        loadNextStep();
}

void GameSearch::loadNextStep()
{
    beginStep(State::Loading);
    m_error.reset();
    m_targetRows = m_rows.size() + rowsPerStep;
    m_remainingRequests = requestsPerStep;
    if (m_archivesKnown)
        continueLoading();
    else
        requestArchives();
}

void GameSearch::cancel()
{
    if (m_state != State::Loading)
        return;
    beginStep(State::Paused);
    emit changed();
}

void GameSearch::setFilter(const GameFilter &filter)
{
    if (m_filter == filter)
        return;
    m_filter = filter;
    if (!m_archivesKnown) {
        emit filterChanged();
        return;
    }
    // A month that is on its way helps every filter. Asking for it again with every change would be a flood
    // of requests while somebody tries out filters.
    const ChessComApi::RequestId running = std::exchange(m_request, 0);
    beginStep(State::Loading);
    m_request = running;
    const quint64 step = m_step;
    beginResetModel();
    m_rows.clear();
    m_nextMonth = 0;
    endResetModel();
    if (m_step == step && running == 0) {
        loadNextStep();
    } else if (m_step == step) {
        m_targetRows = rowsPerStep;
        m_remainingRequests = requestsPerStep;
        appendRows();
        if (m_step == step)
            emit changed();
    }
    emit filterChanged();
}

void GameSearch::requestArchives()
{
    m_request = m_api.archives(m_player, [this](const ApiResult<ArchiveList> &result) { addArchives(result); });
    setState(State::Loading);
}

void GameSearch::addArchives(const ApiResult<ArchiveList> &result)
{
    m_request = 0;
    m_offline = m_offline || result.offline;
    if (!result.value) {
        fail(*result.error);
        return;
    }
    if (result.value->months.isEmpty()) {
        checkClosed();
        return;
    }
    m_archivesKnown = true;
    for (const ArchiveMonth &month : result.value->months)
        m_months.push_back({month});
    const quint64 step = m_step;
    if (m_player.compare(result.value->player, Qt::CaseInsensitive) != 0) {
        m_player = result.value->player;
        emit playerChanged();
    }
    if (m_step == step)
        continueLoading();
}

void GameSearch::checkClosed()
{
    m_request = m_api.isClosed(m_player, [this](const ApiResult<bool> &result) {
        m_request = 0;
        m_offline = m_offline || result.offline;
        if (!result.value) {
            fail(*result.error);
        } else if (*result.value) {
            fail({SourceError::Code::AccountClosed});
        } else {
            m_archivesKnown = true;
            setState(State::Complete);
        }
    });
}

void GameSearch::continueLoading()
{
    const quint64 step = m_step;
    appendRows();
    if (m_step != step)
        return;
    if (m_nextMonth == m_months.size()) {
        setState(State::Complete);
    } else if (m_rows.size() >= m_targetRows) {
        setState(State::Ready);
    } else if (m_remainingRequests == 0) {
        setState(State::Paused);
    } else {
        --m_remainingRequests;
        const std::size_t index = m_nextMonth;
        m_request = m_api.month(m_player, m_months[index].month,
                                [this, index](const ApiResult<MonthGames> &result) { addMonth(index, result); });
        setState(State::Loading);
    }
}

void GameSearch::addMonth(std::size_t index, const ApiResult<MonthGames> &result)
{
    using Code = SourceError::Code;
    m_request = 0;
    m_offline = m_offline || result.offline;
    Month &month = m_months[index];
    if (result.value) {
        month.games.reserve(result.value->games.size());
        for (const ArchivedGame &game : result.value->games)
            month.games.append(game.summary);
        m_skippedGames += result.value->unreadable;
    } else if (const Code code = result.error->code; code == Code::InvalidResponse || code == Code::ResponseTooLarge
               || code == Code::PlayerNotFound || code == Code::AccountClosed) {
        // A single damaged month must not block all older ones.
        ++m_skippedMonths;
    } else {
        fail(*result.error);
        return;
    }
    month.loaded = true;
    continueLoading();
}

void GameSearch::appendRows()
{
    std::vector<Row> rows;
    for (; m_nextMonth < m_months.size(); ++m_nextMonth) {
        const Month &month = m_months[m_nextMonth];
        if (!isWanted(month))
            continue;
        if (!month.loaded)
            break;
        for (qsizetype game = 0; game < month.games.size(); ++game) {
            if (m_filter.accepts(month.games[game]))
                rows.push_back({m_nextMonth, game});
        }
    }
    if (rows.empty())
        return;
    beginInsertRows({}, int(m_rows.size()), int(m_rows.size() + rows.size()) - 1);
    m_rows.insert(m_rows.end(), rows.begin(), rows.end());
    endInsertRows();
}

bool GameSearch::isWanted(const Month &month) const
{
    // One day more on both sides, because the time zones differ.
    return (!m_filter.from.isValid() || month.month.lastDay().addDays(1) >= m_filter.from)
        && (!m_filter.to.isValid() || month.month.firstDay().addDays(-1) <= m_filter.to);
}

int GameSearch::searchedMonths() const
{
    return int(std::count_if(m_months.begin(), m_months.begin() + std::ptrdiff_t(m_nextMonth),
                             [this](const Month &month) { return isWanted(month); }));
}

int GameSearch::totalMonths() const
{
    return int(std::count_if(m_months.begin(), m_months.end(), [this](const Month &month) { return isWanted(month); }));
}

void GameSearch::setState(State state)
{
    m_state = state;
    emit changed();
}

void GameSearch::fail(const SourceError &error)
{
    m_error = error;
    setState(State::Failed);
}

void GameSearch::beginStep(State state)
{
    ++m_step;
    m_state = state;
    m_api.cancel(std::exchange(m_request, 0));
}

const GameSummary &GameSearch::summary(int row) const
{
    const Row &position = m_rows.at(std::size_t(row));
    return m_months.at(position.month).games.at(position.game);
}

ArchiveMonth GameSearch::month(int row) const
{
    return m_months.at(m_rows.at(std::size_t(row)).month).month;
}

int GameSearch::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_rows.size());
}

QVariant GameSearch::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
        return {};
    const GameSummary &game = summary(index.row());
    switch (role) {
    case OpponentRole: return game.opponent().name;
    case ColorRole: return game.color;
    case OutcomeRole: return game.outcome;
    case ReasonRole: return game.reason;
    case PlayerRatingRole: return game.player().rating;
    case OpponentRatingRole: return game.opponent().rating;
    case PlayerAccuracyRole: return toVariant(game.player().accuracy);
    case OpponentAccuracyRole: return toVariant(game.opponent().accuracy);
    case TimeClassRole: return game.timeClass;
    case BaseSecondsRole: return game.timeControl.baseSeconds;
    case IncrementSecondsRole: return game.timeControl.incrementSeconds;
    case SecondsPerMoveRole: return game.timeControl.secondsPerMove;
    case RatedRole: return game.rated;
    case EndTimeRole: return game.endTime;
    case LinkRole: return game.link();
    case VariantRole: return game.variant;
    default: return {};
    }
}

QHash<int, QByteArray> GameSearch::roleNames() const
{
    return {
        {OpponentRole, "opponent"},
        {ColorRole, "color"},
        {OutcomeRole, "outcome"},
        {ReasonRole, "reason"},
        {PlayerRatingRole, "playerRating"},
        {OpponentRatingRole, "opponentRating"},
        {PlayerAccuracyRole, "playerAccuracy"},
        {OpponentAccuracyRole, "opponentAccuracy"},
        {TimeClassRole, "timeClass"},
        {BaseSecondsRole, "baseSeconds"},
        {IncrementSecondsRole, "incrementSeconds"},
        {SecondsPerMoveRole, "secondsPerMove"},
        {RatedRole, "rated"},
        {EndTimeRole, "endTime"},
        {LinkRole, "link"},
        {VariantRole, "variant"},
    };
}

bool GameSearch::canFetchMore(const QModelIndex &parent) const
{
    return !parent.isValid() && m_state == State::Ready;
}

void GameSearch::fetchMore(const QModelIndex &parent)
{
    if (canFetchMore(parent))
        loadMore();
}
