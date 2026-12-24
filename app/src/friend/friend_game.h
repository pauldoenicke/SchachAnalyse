// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "friend/foreground_watch.h"
#include "friend/friend_game_lock.h"
#include "friend/live_clock.h"
#include "friend/room_way.h"
#include "friend/stored_seat.h"
#include "room/participant/participant.h"

#include <QObject>
#include <QQmlEngine>
#include <QTimer>

#include <memory>
#include <optional>
#include <vector>

class GameAnalysis;
class GameSession;

// A game against a friend, as the user interface sees it: where the player is on the way from the lobby to the end of
// the game, what there is to read, and what the player can do. The game itself is on the board of GameSession.
//
// This is the only place that decides about the lock: it is on as long as room::Participant::isPlaying() is true, and
// the access to the seat is stored exactly as long. How the apps find each other is hidden behind RoomWay.
class FriendGame : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY changed FINAL)
    // A game is running in this window, so everything that helps is locked.
    Q_PROPERTY(bool playing READ isPlaying NOTIFY changed FINAL)
    // The player has created the room.
    Q_PROPERTY(bool host READ isHost NOTIFY changed FINAL)
    // The friend can still come (back), for the first game or for another one.
    Q_PROPERTY(bool roomOpen READ isRoomOpen NOTIFY changed FINAL)
    // What went wrong last and what to do. Empty if nothing did
    Q_PROPERTY(QString problem READ problem NOTIFY changed FINAL)

    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged FINAL)
    // Why nobody can be called that. Empty if it is fine
    Q_PROPERTY(QString nameProblem READ nameProblem NOTIFY nameChanged FINAL)
    // Unknown friends are called "Dein Freund".
    Q_PROPERTY(QString friendName READ friendName NOTIFY changed FINAL)

    // What to pass on to the friend, and whether something has to come back
    Q_PROPERTY(QString outgoing READ outgoing NOTIFY changed FINAL)
    Q_PROPERTY(bool expectsText READ expectsText NOTIFY changed FINAL)
    // What the player should know about outgoing
    Q_PROPERTY(QString notice READ notice NOTIFY changed FINAL)
    // Why the text that was entered last is of no use
    Q_PROPERTY(QString textProblem READ textProblem NOTIFY changed FINAL)

    // What kind of room it is
    Q_PROPERTY(QString timeControl READ timeControl NOTIFY changed FINAL)
    Q_PROPERTY(bool fairPlayChecks READ hasFairPlayChecks NOTIFY changed FINAL)

    // About the game
    Q_PROPERTY(bool ownBlack READ isOwnBlack NOTIFY changed FINAL)
    Q_PROPERTY(bool ownTurn READ isOwnTurn NOTIFY changed FINAL)
    Q_PROPERTY(bool connected READ isConnected NOTIFY changed FINAL)
    Q_PROPERTY(bool friendAway READ isFriendAway NOTIFY changed FINAL)
    // The apps are not connected, but a new invitation and a new answer can change that.
    Q_PROPERTY(bool canReconnect READ canReconnect NOTIFY changed FINAL)
    // The room still counts an old connection of this app. The app goes on trying by itself.
    Q_PROPERTY(bool retrying READ isRetrying NOTIFY changed FINAL)
    // The same seat was opened somewhere else. takeOver() brings it back.
    Q_PROPERTY(bool takenOver READ isTakenOver NOTIFY changed FINAL)
    Q_PROPERTY(bool drawOffered READ isDrawOffered NOTIFY changed FINAL) // by this player
    Q_PROPERTY(bool friendOffersDraw READ offersFriendDraw NOTIFY changed FINAL)
    Q_PROPERTY(bool canClaimDraw READ canClaimDraw NOTIFY changed FINAL)
    // Both have moved, so whoever resigns loses.
    Q_PROPERTY(bool counts READ counts NOTIFY changed FINAL)
    // The friend did not accept the last offer.
    Q_PROPERTY(bool drawDeclined READ isDrawDeclined NOTIFY changed FINAL)

    // After the game
    Q_PROPERTY(QString resultText READ resultText NOTIFY changed FINAL)
    Q_PROPERTY(QString endText READ endText NOTIFY changed FINAL)
    Q_PROPERTY(bool hasMoves READ hasMoves NOTIFY changed FINAL)
    Q_PROPERTY(bool fairPlayReported READ isFairPlayReported NOTIFY changed FINAL)
    Q_PROPERTY(QStringList fairPlayHints READ fairPlayHints NOTIFY changed FINAL)
    Q_PROPERTY(bool friendPresent READ isFriendPresent NOTIFY changed FINAL)
    Q_PROPERTY(bool wantsRematch READ wantsRematch NOTIFY changed FINAL)
    Q_PROPERTY(bool friendWantsRematch READ wantsFriendRematch NOTIFY changed FINAL)

    // What changes with time
    Q_PROPERTY(LiveClock whiteClock READ whiteClock NOTIFY timesChanged FINAL)
    Q_PROPERTY(LiveClock blackClock READ blackClock NOTIFY timesChanged FINAL)
    // How long outgoing is valid, for example 14:12
    Q_PROPERTY(QString validFor READ validFor NOTIFY timesChanged FINAL)
    // How long the game waits for whoever has lost the connection
    Q_PROPERTY(QString waitsFor READ waitsFor NOTIFY timesChanged FINAL)

    // The connection still sends the last messages. The window waits for that before it closes.
    Q_PROPERTY(bool closing READ isClosing NOTIFY changed FINAL)

public:
    enum State {
        Lobby, // no room
        Inviting, // The host passes on the invitation. outgoing is empty while it is being prepared, or after a problem.
        Answering, // The guest passes on the answer.
        Connecting, // The host has the answer.
        Invited, // The guest sees what kind of room it is and decides about it.
        Waiting, // Connected, but the first game has not begun yet.
        Returning, // The app was started again during a game. The guest needs another invitation.
        RoomLost, // The app was started again during a game, and it had the room.
        Playing,
        Over, // The game has ended. roomOpen tells whether another one is possible.
        Elsewhere, // Another window plays.
    };
    Q_ENUM(State)

    enum Color { AnyColor, White, Black };
    Q_ENUM(Color)

    // session and analysis have to live longer than this object.
    FriendGame(GameSession *session, GameAnalysis *analysis, QObject *parent = nullptr);
    static FriendGame *create(QQmlEngine *engine, QJSEngine *);

    // Call it once before anything else. The app is locked afterwards if a game was running when it was closed.
    void start(RoomWays ways);

    State state() const;
    bool isPlaying() const { return lock_ && lock_->isPlaying(); }
    bool isHost() const { return isHost_; }
    bool isRoomOpen() const { return way_ != nullptr; }
    QString problem() const { return problem_; }
    QString name() const { return name_; }
    void setName(const QString &name);
    QString nameProblem() const;
    QString friendName() const;
    QString outgoing() const { return way_ ? way_->outgoing() : QString(); }
    bool expectsText() const { return way_ && way_->expectsText(); }
    QString notice() const { return way_ ? way_->notice() : QString(); }
    QString textProblem() const { return textProblem_; }
    QString timeControl() const;
    bool hasFairPlayChecks() const;
    bool isOwnBlack() const;
    bool isOwnTurn() const;
    bool isConnected() const;
    bool isFriendAway() const;
    bool canReconnect() const { return way_ && !way_->isConnected(); }
    bool isRetrying() const { return fullSince_.has_value(); }
    bool isTakenOver() const;
    bool isDrawOffered() const;
    bool offersFriendDraw() const;
    bool canClaimDraw() const;
    bool counts() const { return game() && room::haveBothMoved(game()->game()); }
    bool isDrawDeclined() const { return declinedAt_.has_value(); }
    QString resultText() const;
    QString endText() const;
    bool hasMoves() const;
    bool isFairPlayReported() const { return participant_ && participant_->fairPlayReport(); }
    QStringList fairPlayHints() const;
    bool isFriendPresent() const;
    bool wantsRematch() const;
    bool wantsFriendRematch() const;
    LiveClock whiteClock() const { return times_.white; }
    LiveClock blackClock() const { return times_.black; }
    QString validFor() const { return times_.validFor; }
    QString waitsFor() const { return times_.waitsFor; }
    bool isClosing() const { return !closing_.empty(); }

    // Looks right now whether another window has begun or ended a game.
    void refreshLock();
    // Whether the text is an invitation or an answer. enter() takes it.
    bool recognizes(const QString &text) const { return ways_.recognizes(text); }

    // Without a clock if seconds is 0.
    Q_INVOKABLE void createRoom(int seconds, int increment, FriendGame::Color color, bool fairPlayChecks);
    // What the friend has sent: an invitation or an answer
    Q_INVOKABLE void enter(const QString &text);
    Q_INVOKABLE void enterClipboard();
    Q_INVOKABLE void copyOutgoing() const;
    Q_INVOKABLE void renewInvitation();
    Q_INVOKABLE void join();
    Q_INVOKABLE void resign();
    Q_INVOKABLE void agreeToDraw(); // offers one or accepts the offer of the friend
    Q_INVOKABLE void declineDraw();
    Q_INVOKABLE void claimDraw();
    Q_INVOKABLE void agreeToRematch();
    Q_INVOKABLE void takeOver();
    // Gives up a running game, but still shows how it ended. Otherwise leads back to the lobby.
    Q_INVOKABLE void leave();
    // Ends the game and the room, as before closing the window.
    Q_INVOKABLE void close();
    // Shows the finished game as one like any other. Asks first if unsaved moves would be lost.
    Q_INVOKABLE void openInAnalysis();
    Q_INVOKABLE void dismissProblem();

signals:
    void changed();
    void nameChanged();
    void timesChanged();
    // The user has pasted or dropped an invitation or an answer somewhere.
    void textEntered();
    // A new game is on the board.
    void gameBegun();
    void openedInAnalysis();

private:
    struct Times {
        LiveClock white;
        LiveClock black;
        QString validFor;
        QString waitsFor;

        bool operator==(const Times &) const = default;
    };

    void resume();
    bool begin(std::unique_ptr<RoomWay> way, bool isHost);
    void enterAnotherRoom(const QString &text);
    void createParticipant(const room::Access &access);
    void useSecret(const QByteArray &secret);
    void update();
    void handleEnd();
    bool triesAgain();
    void showGame();
    void followDrawOffer();
    void updateTimes();
    void dropParticipant();
    void dropWay();

    const room::FollowedGame *game() const { return participant_ ? participant_->game() : nullptr; }
    // The running or last one as far as it is known, also after a restart of the app
    core::Game shownGame() const;
    core::Color ownColor() const;
    std::optional<room::PlayerState> friendState() const;

    GameSession *const session_;
    GameAnalysis *const analysis_;
    RoomWays ways_;
    std::unique_ptr<FriendGameLock> lock_;
    std::unique_ptr<ForegroundWatch> foreground_;

    // Every way has to live longer than its participant.
    std::vector<std::unique_ptr<RoomWay>> closing_;
    std::unique_ptr<RoomWay> way_;
    std::vector<std::unique_ptr<room::Participant>> dropped_; // deleted once control has left them
    std::unique_ptr<room::Participant> participant_;
    std::optional<StoredSeat> restored_; // from before a restart, until the host has told how the game stands
    std::optional<StoredSeat> saved_; // what the file contains
    bool isHost_ = false;
    room::RoomTerms terms_; // of the own room
    bool answered_ = false; // The host has the answer of the friend.
    bool joins_ = false; // The guest has agreed to the room.
    std::optional<room::milliseconds> fullSince_; // The room does not know yet that the old connection is gone.
    std::unique_ptr<room::Alarm> nextTry_;
    std::optional<room::milliseconds> interruptedSince_;

    QString name_;
    QString friendName_; // last known
    QString problem_;
    QString textProblem_;
    QString endText_; // if the game has no end that the host has told
    int shownNumber_ = 0; // of the game on the board
    QString date_; // of its beginning, as in PGN
    bool offered_ = false;
    std::optional<int> declinedAt_; // number of moves
    Times times_;
    QTimer clock_;
};
