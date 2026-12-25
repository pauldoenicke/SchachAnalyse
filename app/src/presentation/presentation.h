// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/presentation/shared_evaluation.h"
#include "room/presentation/shared_view.h"

#include <QObject>
#include <QPointer>
#include <QQmlEngine>

#include <optional>
#include <vector>

class FriendGame;
class GameAnalysis;
class GameSession;

namespace room {
class Participant;
}

// Two apps look at the same finished game together. One leads, and the board of the other follows it. Both show the
// same analysis: the results of the game come from the app that began, the lines of the board from the leader.
//
// The room of FriendGame carries everything. This object connects it with board and analysis, and QML only shows it.
class Presentation : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(Role role READ role NOTIFY changed FINAL)
    Q_PROPERTY(bool active READ isActive NOTIFY changed FINAL)
    // After a game against a friend who is still in the room: „Gemeinsam analysieren“
    Q_PROPERTY(bool canStart READ canStart NOTIFY changed FINAL)
    // Why not, if the friend in the room has not played the last game here. Empty otherwise.
    Q_PROPERTY(QString notTogether READ notTogether NOTIFY changed FINAL)
    // For example „Du präsentierst. Ben sieht dein Brett.“
    Q_PROPERTY(QString status READ status NOTIFY changed FINAL)
    // What else there is to know, also after the end. Empty if there is nothing
    Q_PROPERTY(QString note READ note NOTIFY changed FINAL)
    // The other app gets what happens here. Otherwise the connection is interrupted.
    Q_PROPERTY(bool connected READ isConnected NOTIFY changed FINAL)

public:
    enum Role {
        None,
        Leading,
        Following, // The board shows what the leader shows.
        LookingAround, // follows nobody, but the other one still leads
    };
    Q_ENUM(Role)

    // All of them have to live longer than this object.
    Presentation(FriendGame *friendGame, GameSession *session, GameAnalysis *analysis, QObject *parent = nullptr);
    static Presentation *create(QQmlEngine *engine, QJSEngine *);

    Role role() const { return role_; }
    bool isActive() const { return role_ != None; }
    bool canStart() const;
    QString notTogether() const;
    QString status() const;
    QString note() const;
    bool isConnected() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void handOver();
    Q_INVOKABLE void takeControl();
    Q_INVOKABLE void lookAround();
    Q_INVOKABLE void followAgain();
    // For both apps. Each keeps its analysis.
    Q_INVOKABLE void end();
    Q_INVOKABLE void dismissNote();

    // The app is hidden on a phone, so the own analysis stops. The other app tells why nothing happens.
    void setInBackground(bool inBackground);

signals:
    void changed();
    // The board shows the presented game in the analysis now.
    void begun();

private:
    room::Participant *participant() const;
    void update();
    void refresh();
    void watch(room::Participant *participant);
    // The game of the presentation is on the board, and nothing waits for a decision about it.
    bool isGameOnBoard() const;
    void begin();
    void finish(bool endedByOther);
    // Ends it from here, with a note why
    void stop(const QString &note);
    // Only the newest view of a turn of the event loop is shown, see showLeaderView().
    void queueLeaderView();
    void showLeaderView();
    void sendView();
    void shareGame();
    void queue(int node, bool forGame);
    void sendQueued();
    void receive(const std::vector<room::SharedEvaluation> &evaluations);
    void takeWaiting();

    FriendGame *const friendGame_;
    GameSession *const session_;
    GameAnalysis *const analysis_;
    QPointer<room::Participant> watched_;
    Role role_ = None;
    bool steers_ = false; // whether the board follows right now
    int audience_ = -1; // of the presentation that the other app has got everything for
    bool endedHere_ = false;
    bool ending_ = false; // This app has ended it, but the room has not answered yet.
    bool hadGame_ = false; // The game has been on the board during this presentation.
    bool awaitsGame_ = false; // This app puts the game on the board, which has not happened yet.
    bool showsLater_ = false; // The leader's view will be shown in the next turn of the event loop.
    int sharedMoves_ = 0; // moves that views of the leader have added to the game
    const core::Game::Node *countedStart_ = nullptr; // of the game that sharedMoves_ is about
    bool inBackground_ = false;
    bool updating_ = false;
    bool updatesAgain_ = false;
    QString note_;
    QString ownNote_; // why this app ends it
    std::optional<room::SharedView> sentView_;
    std::optional<room::SharedView> shownView_;
    std::vector<std::pair<int, bool>> queued_; // results to share, as node and forGame
    // Until their position is on the board, or until it follows the leader. The newest one for each position.
    std::vector<room::SharedEvaluation> waiting_;
};
