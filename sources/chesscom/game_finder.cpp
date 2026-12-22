// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/game_finder.h"

#include "sources/input/text_games.h"
#include "sources/input/username.h"

#include <algorithm>
#include <utility>

namespace {

using Code = SourceError::Code;

constexpr int maxMonthRequests = 24;

GameLink::Kind kindOf(const GameSummary &game)
{
    return game.timeClass == GameSummary::Daily ? GameLink::Kind::Daily : GameLink::Kind::Live;
}

std::optional<qint64> newestLiveId(const QList<ArchivedGame> &games)
{
    std::optional<qint64> newest;
    for (const auto &[summary, pgn] : games) {
        if (kindOf(summary) == GameLink::Kind::Live)
            newest = std::max(newest.value_or(0), summary.id);
    }
    return newest;
}

// Without a usable archive, another one can still contain the game.
bool concernsOnlyOneArchive(Code code)
{
    return code == Code::PlayerNotFound || code == Code::AccountClosed || code == Code::InvalidResponse
        || code == Code::ResponseTooLarge;
}

} // namespace

GameFinder::GameFinder(ChessComApi &api, QObject *parent) : QObject(parent), m_api(api) { }

GameFinder::~GameFinder()
{
    cancel();
}

void GameFinder::cancel()
{
    m_api.cancel(std::exchange(m_request, 0));
}

void GameFinder::fail(const SourceError &error)
{
    emit failed(error);
}

void GameFinder::find(const GameLink &link)
{
    cancel();
    m_link = link;
    m_request = m_api.gameInfo(link, [this](const ApiResult<GameInfo> &result) { useGameInfo(result); });
}

void GameFinder::useGameInfo(const ApiResult<GameInfo> &result)
{
    m_request = 0;
    if (!result.value) {
        switch (result.error->code) {
        case Code::ServerFailure:
        case Code::InvalidResponse:
        case Code::ResponseTooLarge:
        case Code::RedirectRefused:
        case Code::AccountClosed: // 410, so the address itself is gone.
            emit usernameNeeded();
            return;
        default:
            fail(*result.error);
            return;
        }
    }
    const GameInfo &info = *result.value;
    if (!info.finished) {
        fail({Code::GameNotFinished});
        return;
    }
    if (!info.variant.isEmpty()) {
        fail({Code::UnsupportedVariant, info.variant});
        return;
    }

    m_endTime = info.endTime;
    m_places.clear();
    // Pacific time. Close to the end of a month, daylight saving time could decide, so also try the
    // neighboring month.
    const QDate day = info.endTime.addSecs(-8 * 60 * 60).date();
    QList<ArchiveMonth> months;
    for (const int offset : {0, 1, -1}) {
        const ArchiveMonth month = ArchiveMonth::of(day.addDays(offset));
        if (!months.contains(month))
            months.append(month);
    }
    for (const ArchiveMonth &month : months) {
        for (const QString &player : {info.white, info.black}) {
            if (isUsername(player))
                m_places.push_back({player, month});
        }
    }
    searchPlaces();
}

void GameFinder::searchPlaces()
{
    if (m_places.empty()) {
        constexpr qint64 archiveDelay = 24 * 60 * 60;
        const bool recent = m_endTime.secsTo(QDateTime::currentDateTimeUtc()) < archiveDelay;
        fail({recent ? Code::GameNotArchivedYet : Code::GameNotFound});
        return;
    }
    const Place place = m_places.front();
    m_places.pop_front();
    m_request = m_api.month(place.player, place.month, [this](const ApiResult<MonthGames> &result) {
        m_request = 0;
        if (result.value) {
            if (reportIfContained(*result.value))
                return;
        } else if (!concernsOnlyOneArchive(result.error->code)) {
            fail(*result.error);
            return;
        }
        searchPlaces();
    });
}

void GameFinder::open(const GameLink &link, const QString &player, ArchiveMonth month)
{
    cancel();
    m_link = link;
    m_request = m_api.month(player, month, [this](const ApiResult<MonthGames> &result) {
        m_request = 0;
        if (!result.value)
            fail(*result.error);
        else if (!reportIfContained(*result.value))
            fail({Code::GameNotFound});
    });
}

void GameFinder::findWithPlayer(const GameLink &link, const QString &player)
{
    cancel();
    m_link = link;
    m_player = player;
    m_request = m_api.archives(player, [this](const ApiResult<ArchiveList> &result) { useArchives(result); });
}

void GameFinder::useArchives(const ApiResult<ArchiveList> &result)
{
    m_request = 0;
    if (!result.value) {
        fail(*result.error);
        return;
    }
    m_player = result.value->player;
    m_months = result.value->months;
    m_first = 0;
    m_last = 0;
    m_remainingRequests = maxMonthRequests;
    // Without a bisection, the game is probably one of the newest.
    if (canBisect()) {
        std::reverse(m_months.begin(), m_months.end());
        m_last = m_months.size();
    }
    searchMonths();
}

void GameFinder::searchMonths()
{
    m_middle = m_first + (m_last - m_first) / 2;
    requestMonth(m_middle);
}

void GameFinder::requestMonth(qsizetype index)
{
    if (index >= m_months.size() || m_remainingRequests == 0) {
        fail({index >= m_months.size() ? Code::GameNotFound : Code::GameNotAmongRecent});
        return;
    }
    --m_remainingRequests;
    m_request = m_api.month(m_player, m_months[index],
                            [this, index](const ApiResult<MonthGames> &result) { useMonth(index, result); });
}

void GameFinder::useMonth(qsizetype index, const ApiResult<MonthGames> &result)
{
    m_request = 0;
    if (!result.value && !concernsOnlyOneArchive(result.error->code)) {
        fail(*result.error);
        return;
    }
    const MonthGames month = result.value.value_or(MonthGames());
    if (reportIfContained(month))
        return;

    if (!canBisect()) {
        requestMonth(index + 1);
        return;
    }
    const std::optional<qint64> newest = newestLiveId(month.games);
    const bool tooOld = newest && *newest < m_link.id.toLongLong();
    if (m_first == m_last) {
        // Live games end soon after they begin, so later months cannot contain it either.
        if (newest && !tooOld)
            fail({Code::GameNotFound});
        else
            requestMonth(index + 1);
        return;
    }
    if (tooOld)
        m_first = index + 1;
    else if (!newest && index + 1 < m_last) {
        // This month does not tell anything, so ask the next one.
        requestMonth(index + 1);
        return;
    } else {
        m_last = m_middle;
    }
    searchMonths();
}

bool GameFinder::reportIfContained(const MonthGames &month)
{
    const QUuid uuid = m_link.hasUuid() ? QUuid::fromString(m_link.id) : QUuid();
    const qint64 id = m_link.id.toLongLong();
    const auto game = std::find_if(month.games.begin(), month.games.end(), [&](const ArchivedGame &candidate) {
        const GameSummary &summary = candidate.summary;
        return m_link.hasUuid() ? summary.uuid == uuid : summary.id == id && kindOf(summary) == m_link.kind;
    });
    if (game == month.games.end())
        return false;
    const LoadResult result = readArchivedGame(*game);
    if (result.error)
        fail(*result.error);
    else
        emit found(result);
    return true;
}
