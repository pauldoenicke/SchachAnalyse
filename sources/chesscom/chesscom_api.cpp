// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/chesscom/chesscom_api.h"

#include "sources/input/username.h"

#include <QJsonDocument>
#include <QTimeZone>

#include <algorithm>
#include <utility>

namespace {

// Past months hardly ever change. Only the accuracy can be added later.
QDateTime freshSince(ArchiveMonth month)
{
    constexpr int trustedDays = 30;
    // The API can be some hours behind.
    const QDateTime complete = month.lastDay().addDays(3).startOfDay(QTimeZone::UTC);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    return now < complete ? QDateTime() : std::max(complete, now.addDays(-trustedDays));
}

} // namespace

ChessComApi::ChessComApi(HttpClient &client, const ChessComServers &servers) : m_client(client), m_servers(servers) { }

template<typename T, typename Parser>
ChessComApi::RequestId ChessComApi::request(const QUrl &url, const HttpClient::Caching &caching,
                                            SourceError::Code notFound, Parser parse, Callback<T> callback)
{
    return m_client.get(url, caching, [this, url, notFound, parse, callback = std::move(callback)](const HttpResult &http) {
        ApiResult<T> result;
        result.offline = http.offline;
        if (http.status == 404) {
            // A real answer of the interface is JSON. Anything else means that the address is gone.
            const bool known = QJsonDocument::fromJson(http.body).isObject();
            result.error = SourceError{known ? notFound : SourceError::Code::InvalidResponse, url.toString()};
        } else if (http.status == 410) {
            result.error = SourceError{SourceError::Code::AccountClosed};
        } else if (http.error) {
            result.error = http.error;
        } else {
            result.value = parse(http.body);
            if (!result.value) {
                m_client.forget(url);
                result.error = SourceError{SourceError::Code::InvalidResponse, url.toString()};
            }
        }
        callback(result);
    });
}

ChessComApi::RequestId ChessComApi::archives(const QString &player, Callback<ArchiveList> callback)
{
    return request<ArchiveList>(playerUrl(player, QStringLiteral("/games/archives")), {},
                                SourceError::Code::PlayerNotFound,
                                [player](const QByteArray &json) { return parseArchiveList(json, player); },
                                std::move(callback));
}

ChessComApi::RequestId ChessComApi::month(const QString &player, ArchiveMonth month, Callback<MonthGames> callback)
{
    const QString path = QStringLiteral("/games/%1/%2").arg(month.year, 4, 10, QChar(u'0')).arg(month.month, 2, 10, QChar(u'0'));
    return request<MonthGames>(playerUrl(player, path), {.freshSince = freshSince(month)},
                               SourceError::Code::PlayerNotFound,
                               [player](const QByteArray &json) { return parseMonth(json, player); },
                               std::move(callback));
}

ChessComApi::RequestId ChessComApi::isClosed(const QString &player, Callback<bool> callback)
{
    return request<bool>(playerUrl(player, {}), {}, SourceError::Code::PlayerNotFound, parseIsClosed, std::move(callback));
}

ChessComApi::RequestId ChessComApi::gameInfo(const GameLink &link, Callback<GameInfo> callback)
{
    QUrl url = m_servers.website;
    const QString kind = link.kind == GameLink::Kind::Daily ? QStringLiteral("daily") : QStringLiteral("live");
    url.setPath(QStringLiteral("/callback/%1/game/%2").arg(kind, link.id));
    // Never from the cache, because a running game must not pass as finished or the other way round.
    return request<GameInfo>(url, {.enabled = false}, SourceError::Code::GameNotFound, parseGameInfo, std::move(callback));
}

QUrl ChessComApi::playerUrl(const QString &player, const QString &rest) const
{
    Q_ASSERT(isUsername(player)); // Therefore nothing has to be escaped.
    QUrl url = m_servers.api;
    url.setPath(QStringLiteral("/pub/player/") + player.toLower() + rest);
    return url;
}
