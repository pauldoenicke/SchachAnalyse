// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/game_source.h"

#include "sources/input/text_games.h"
#include "sources/input/username.h"

#include <QStandardPaths>

#include <utility>

namespace {

HttpSettings withServers(HttpSettings http, const ChessComServers &servers)
{
    http.servers = {servers.api, servers.website};
    return http;
}

} // namespace

GameSourceSettings defaultGameSourceSettings()
{
    GameSourceSettings settings;
#ifdef Q_OS_WASM
    settings.canIdentifyGames = false; // The browser also has its own cache.
#else
    settings.http.cacheFolder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/chess.com");
#endif
    return settings;
}

GameSource::GameSource(const GameSourceSettings &settings, QObject *parent)
    : QObject(parent), m_client(withServers(settings.http, settings.servers)), m_api(m_client, settings.servers),
      m_search(m_api), m_finder(m_api), m_canIdentifyGames(settings.canIdentifyGames)
{
    connect(&m_client, &HttpClient::waitingUntilChanged, this, &GameSource::waitingUntilChanged);
    connect(&m_finder, &GameFinder::found, this, &GameSource::finish);
    connect(&m_finder, &GameFinder::failed, this,
            &GameSource::fail);
    connect(&m_finder, &GameFinder::usernameNeeded, this, &GameSource::askForUsername);
}

void GameSource::open(const QString &text)
{
    later([this, text] { openInput(readInput(text)); });
}

void GameSource::openSearchResult(int row)
{
    const GameSummary &game = m_search.summary(row);
    if (!game.isStandardChess()) {
        later([this, variant = game.variant] { fail({SourceError::Code::UnsupportedVariant, variant}); });
        return;
    }
    const GameLink link{game.timeClass == GameSummary::Daily ? GameLink::Kind::Daily : GameLink::Kind::Live,
                        QString::number(game.id)};
    later([this, link, player = m_search.player(), month = m_search.month(row)] {
        m_triesNameInLink = false;
        m_finder.open(link, player, month);
    });
}

void GameSource::later(const std::function<void()> &action)
{
    m_finder.cancel();
    const quint64 call = ++m_call;
    setState(State::Loading);
    // The caller first gets the control back, so that all kinds of input behave the same.
    QMetaObject::invokeMethod(
        this,
        [this, action, call] {
            if (call == m_call)
                action();
        },
        Qt::QueuedConnection);
}

void GameSource::openInput(const Input &input)
{
    using Code = SourceError::Code;
    switch (input.kind) {
    case Input::Kind::Empty: finish({.error = SourceError{Code::EmptyInput}}); break;
    case Input::Kind::Unknown: finish({.error = SourceError{Code::UnknownInput}}); break;
    case Input::Kind::UnsupportedLink: finish({.error = SourceError{Code::UnsupportedLink}}); break;
    case Input::Kind::Pgn: finish(readPgnText(input.text)); break;
    case Input::Kind::Fen: finish(readFenText(input.text)); break;
    case Input::Kind::GameLink: openLink(input.link); break;
    case Input::Kind::Username:
        setState(State::Idle);
        m_search.search(input.username);
        emit searchStarted();
        break;
    }
}

void GameSource::openLink(const GameLink &link)
{
    m_link = link;
    m_triesNameInLink = false;
    if (m_canIdentifyGames)
        m_finder.find(link);
    else
        askForUsername();
}

void GameSource::askForUsername()
{
    if (m_link.username.isEmpty()) {
        setState(State::WaitingForUsername);
        return;
    }
    m_triesNameInLink = true;
    m_finder.findWithPlayer(m_link, m_link.username);
}

void GameSource::openWithUsername(const QString &username)
{
    if (m_state != State::WaitingForUsername)
        return;
    const QString name = username.trimmed();
    if (!isUsername(name)) {
        emit failed({SourceError::Code::InvalidUsername});
        return;
    }
    m_triesNameInLink = false;
    setState(State::Loading);
    m_finder.findWithPlayer(m_link, name);
}

void GameSource::cancel()
{
    ++m_call;
    m_finder.cancel();
    setState(State::Idle);
}

void GameSource::fail(const SourceError &error)
{
    using Code = SourceError::Code;
    const bool isWrongName = error.code == Code::PlayerNotFound || error.code == Code::AccountClosed
        || error.code == Code::GameNotFound || error.code == Code::GameNotAmongRecent;
    if (m_triesNameInLink && isWrongName)
        setState(State::WaitingForUsername);
    else
        finish({.error = error});
}

void GameSource::finish(const LoadResult &result)
{
    setState(State::Idle);
    if (result.error)
        emit failed(*result.error);
    else
        emit loaded(result);
}

void GameSource::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}
