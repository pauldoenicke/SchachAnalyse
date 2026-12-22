// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/chesscom/game_finder.h"
#include "sources/input/input.h"
#include "sources/loaded_game.h"
#include "sources/search/game_search.h"

#include <QObject>

#include <functional>

struct GameSourceSettings {
    ChessComServers servers = {};
    HttpSettings http = {}; // The servers are filled in.
    // The browser forbids the request that finds the players of a linked game.
    bool canIdentifyGames = true;
};

// Settings for the current platform with a cache in the folder for the app
GameSourceSettings defaultGameSourceSettings();

// The one way games get into the app. Takes everything that somebody can type or paste: a username,
// a link to a game, PGN or FEN. All results arrive as signals after open() has returned.
class GameSource : public QObject
{
    Q_OBJECT

public:
    enum class State {
        Idle,
        Loading,
        WaitingForUsername, // Chess.com did not name the players of the linked game, see openWithUsername().
    };
    Q_ENUM(State)

    explicit GameSource(const GameSourceSettings &settings = defaultGameSourceSettings(), QObject *parent = nullptr);

    // Replaces a call that is still running. Ends with exactly one of loaded, searchStarted, failed
    // or the state WaitingForUsername.
    void open(const QString &text);
    // Continues with the last link and the name of one of its players.
    void openWithUsername(const QString &username);
    // Opens a row of search().
    void openSearchResult(int row);
    void cancel();

    State state() const { return m_state; }
    // Set while Chess.com asks the app to wait, otherwise invalid. Applies to the search as well.
    QDateTime waitingUntil() const { return m_client.waitingUntil(); }

    GameSearch *search() { return &m_search; }

signals:
    void stateChanged();
    void waitingUntilChanged();
    void loaded(const LoadResult &result);
    void searchStarted(); // The text was a username. search() shows the games.
    void failed(const SourceError &error);

private:
    void openInput(const Input &input);
    void openLink(const GameLink &link);
    void askForUsername();
    void later(const std::function<void()> &action);
    void fail(const SourceError &error);
    void finish(const LoadResult &result);
    void setState(State state);

    HttpClient m_client;
    ChessComApi m_api;
    GameSearch m_search;
    GameFinder m_finder;
    bool m_canIdentifyGames;
    State m_state = State::Idle;
    GameLink m_link;
    bool m_triesNameInLink = false; // If it turns out to be wrong, the user has to name somebody.
    quint64 m_call = 0; // number of the last open(), so that older results are dropped
};
