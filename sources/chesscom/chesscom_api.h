// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/archive_parser.h"
#include "sources/chesscom/game_info_parser.h"
#include "sources/chesscom/http_client.h"
#include "sources/input/chesscom_link.h"

#include <functional>

struct ChessComServers {
    QUrl api{QStringLiteral("https://api.chess.com")};
    QUrl website{QStringLiteral("https://www.chess.com")};
};

template<typename T>
struct ApiResult {
    std::optional<T> value;
    bool offline = false; // comes from the cache, because the server could not be reached
    std::optional<SourceError> error; // set exactly if there is no value
};

// Requests to Chess.com with parsed answers. The archives belong to the public API, see
// https://www.chess.com/news/view/published-data-api. Usernames have to be valid.
class ChessComApi
{
public:
    using RequestId = HttpClient::RequestId;
    template<typename T>
    using Callback = std::function<void(const ApiResult<T> &)>;

    ChessComApi(HttpClient &client, const ChessComServers &servers);

    RequestId archives(const QString &player, Callback<ArchiveList> callback);
    RequestId month(const QString &player, ArchiveMonth month, Callback<MonthGames> callback);
    RequestId isClosed(const QString &player, Callback<bool> callback);
    // Not part of the public API. It can disappear at any time and is not available in the browser.
    RequestId gameInfo(const GameLink &link, Callback<GameInfo> callback);

    void cancel(RequestId id) { m_client.cancel(id); }

private:
    template<typename T, typename Parser>
    RequestId request(const QUrl &url, const HttpClient::Caching &caching, SourceError::Code notFound, Parser parse,
                      Callback<T> callback);
    QUrl playerUrl(const QString &player, const QString &rest) const;

    HttpClient &m_client;
    ChessComServers m_servers;
};
