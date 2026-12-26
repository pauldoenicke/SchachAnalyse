// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "friend/foreground_watch.h"
#include "friend/friend_game_archive.h"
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

    // What the players have to do to get connected. Empty while the apps look for each other by themselves.
    Q_PROPERTY(QList<RoomStep> steps READ steps NOTIFY stepsChanged FINAL)
    // Something to know about these steps
    Q_PROPERTY(QString stepsHint READ stepsHint NOTIFY stepsChanged FINAL)
    // What the button for copying outgoing is called
    Q_PROPERTY(QString copyAction READ copyAction NOTIFY stepsChanged FINAL)
    // What to enter in the lobby
    Q_PROPERTY(QString invitationLabel READ invitationLabel CONSTANT FINAL)
    // Component with the settings of the connection, with a function reset(). Empty if it has none
    Q_PROPERTY(QUrl connectionSettings READ connectionSettings CONSTANT FINAL)
    // Whether renewInvitation() makes another invitation
    Q_PROPERTY(bool canRenew READ canRenew NOTIFY changed FINAL)
    // What to pass on to the friend, and whether something has to come back
    Q_PROPERTY(QString outgoing READ outgoing NOTIFY changed FINAL)
    Q_PROPERTY(bool expectsText READ expectsText NOTIFY changed FINAL)
    // What the player should know about outgoing
    Q_PROPERTY(QString notice READ notice NOTIFY changed FINAL)
    // Why the text that was entered last is of no use
    Q_PROPERTY(QString textProblem READ textProblem NOTIFY changed FINAL)

    // What kind of room it is
    // Nobody plays here: one presents a finished game to the other, see Presentation.
    Q_PROPERTY(bool presentationRoom READ isPresentationRoom NOTIFY changed FINAL)
    // The presented game, for example Morphy – Duke Karl, and 1-0 · 1858
    Q_PROPERTY(QString presentedPlayers READ presentedPlayers NOTIFY changed FINAL)
    Q_PROPERTY(QString presentedDetails READ presentedDetails NOTIFY changed FINAL)
    // Why the game on the board cannot be presented right now. Empty if present() can begin
    Q_PROPERTY(QString presentProblem READ presentProblem NOTIFY changed FINAL)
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
    // The player has resigned, but the friend does not know it yet.
    Q_PROPERTY(bool resigning READ isResigning NOTIFY changed FINAL)
    // The friend did not accept the last offer.
    Q_PROPERTY(bool drawDeclined READ isDrawDeclined NOTIFY changed FINAL)

    // After the game
    Q_PROPERTY(QString resultText READ resultText NOTIFY changed FINAL)
    Q_PROPERTY(QString endText READ endText NOTIFY changed FINAL)
    Q_PROPERTY(bool hasMoves READ hasMoves NOTIFY changed FINAL)
    // Name of the file if the app has kept the last game, and why it could not
    Q_PROPERTY(QString keptAs READ keptAs NOTIFY changed FINAL)
    Q_PROPERTY(QString keepProblem READ keepProblem NOTIFY changed FINAL)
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

    // Before the first room, the user has to decide whether the app keeps the games: decide() or cancelDecision().
    Q_PROPERTY(bool decisionNeeded READ isDecisionNeeded NOTIFY changed FINAL)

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

    // All of them have to live longer than this object.
    FriendGame(GameSession *session, GameAnalysis *analysis, FriendGameArchive *archive, QObject *parent = nullptr);
    static FriendGame *create(QQmlEngine *engine, QJSEngine *);

    // Call it once before anything else. The app is locked afterwards if a game was running when it was closed.
    // isAlone: no other window can be open, so whatever says that one plays is left over from the past.
    void start(RoomWays ways, bool isAlone = false);

    State state() const;
    bool isPlaying() const { return lock_ && lock_->isPlaying(); }
    bool isHost() const { return isHost_; }
    bool isRoomOpen() const { return way_ != nullptr; }
    QString problem() const { return problem_; }
    QString name() const { return name_; }
    void setName(const QString &name);
    QString nameProblem() const;
    QString friendName() const;
    const QList<RoomStep> &steps() const { return steps_; }
    QString stepsHint() const { return way_ ? way_->hint() : QString(); }
    QString copyAction() const;
    QString invitationLabel() const { return ways_.invitationLabel(); }
    QUrl connectionSettings() const { return ways_.settings; }
    bool canRenew() const { return way_ && isHost_ && way_->canRenew(); }
    QString outgoing() const { return way_ ? way_->outgoing() : QString(); }
    bool expectsText() const { return way_ && way_->expectsText(); }
    QString notice() const { return way_ ? way_->notice() : QString(); }
    QString textProblem() const { return textProblem_; }
    bool isPresentationRoom() const;
    QString presentedPlayers() const;
    QString presentedDetails() const;
    QString presentProblem() const;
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
    bool counts() const { return room::haveBothMoved(shownGame()); }
    bool isResigning() const { return resigns_; }
    bool isDrawDeclined() const { return declinedAt_.has_value(); }
    QString resultText() const;
    QString endText() const;
    bool hasMoves() const;
    QString keptAs() const { return keptAs_; }
    QString keepProblem() const { return keepProblem_; }
    bool isDecisionNeeded() const { return static_cast<bool>(undecided_); }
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
    // Its seat in the room, if there is one. Changes are announced with changed().
    room::Participant *participant() const { return participant_.get(); }
    // Whether the text is an invitation or an answer. enter() takes it.
    bool recognizes(const QString &text) const { return ways_.recognizes(text); }

    // Goes on with what the question has interrupted.
    Q_INVOKABLE void decide(bool keepsGames);
    Q_INVOKABLE void cancelDecision();

    // Without a clock if seconds is 0.
    Q_INVOKABLE void createRoom(int seconds, int increment, FriendGame::Color color, bool fairPlayChecks);
    // Creates a room in which the finished game on the board is presented to the friend. Never during a game.
    Q_INVOKABLE void present();
    // What the friend has sent: an invitation or an answer
    Q_INVOKABLE void enter(const QString &text);
    Q_INVOKABLE void enterClipboard();
    Q_INVOKABLE void copyOutgoing() const;
    Q_INVOKABLE void renewInvitation();
    Q_INVOKABLE void join();
    // Without a connection, the friend gets to know it as soon as there is one again.
    Q_INVOKABLE void resign();
    Q_INVOKABLE void agreeToDraw(); // offers one or accepts the offer of the friend
    Q_INVOKABLE void declineDraw();
    Q_INVOKABLE void claimDraw();
    Q_INVOKABLE void agreeToRematch();
    Q_INVOKABLE void takeOver();
    // Gives up a running game, but still shows how it ended. Otherwise leads back to the lobby. An unsaved
    // finished game stays on the board, unless the user has given it up, see GameSession::LeaveRoom.
    Q_INVOKABLE void leave();
    // Shows the finished game as one like any other. Asks first if unsaved moves would be lost.
    Q_INVOKABLE void openInAnalysis();
    Q_INVOKABLE void dismissProblem();

signals:
    void changed();
    void nameChanged();
    void stepsChanged();
    void timesChanged();
    // The user has pasted or dropped an invitation or an answer somewhere.
    void textEntered();
    // A new game is on the board.
    void gameBegun();
    void openedInAnalysis();
    // The finished game is in this file now.
    void gameKept(const QUrl &file);
    // The user has left the room.
    void left();

private:
    struct Times {
        LiveClock white;
        LiveClock black;
        QString validFor;
        QString waitsFor;

        bool operator==(const Times &) const = default;
    };

    void resume();
    // The app is in front again after the system had stopped it.
    void wakeUp();
    // Opens the way unless something speaks against it. Then nothing changes, and problem_ tells why.
    bool begin(std::unique_ptr<RoomWay> way, bool isHost, bool storesSeat);
    void useWay(std::unique_ptr<RoomWay> way, bool isHost);
    void enterAnotherRoom(const QString &text);
    // Asks once whether the app keeps the games. Returns true if it has to wait for the answer.
    bool asksFirst(std::function<void()> next);
    void createParticipant(const room::Access &access);
    void useSecret(const QByteArray &secret);
    void update();
    void sendResignation();
    // Without a stored seat, the app would not be locked any more after a crash.
    QString seatProblem() const;
    void giveUpUnstoredGame();
    void handleEnd();
    void keepGame();
    // The user has saved the game that is on the board, wherever that was.
    void noteFile();
    bool triesAgain();
    // Before anything about a new game is stored or shown
    void prepareGame();
    void forgetGame();
    void showGame();
    void followDrawOffer();
    // In a room for a presentation: the guest gets the game, the host begins, and both leave at the end.
    void followPresentation();
    std::optional<room::PresentationInfo> presentationInfo() const;
    void updateSteps();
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
    FriendGameArchive *const archive_;
    RoomWays ways_;
    std::unique_ptr<FriendGameLock> lock_;
    std::unique_ptr<ForegroundWatch> foreground_;
    bool wasStopped_ = false; // since the app was in front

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
    bool presentedGameShown_ = false; // The guest has put the presented game on the board.
    bool presentationAsked_ = false; // The host has asked to begin the presentation.
    bool waitsForPresentedGame_ = false; // The guest has been asked about the game that the presented one replaces.
    std::optional<room::milliseconds> fullSince_; // The room does not know yet that the old connection is gone.
    std::unique_ptr<room::Alarm> nextTry_;
    std::optional<room::milliseconds> interruptedSince_;

    std::function<void()> undecided_; // waits for decide()
    bool resigns_ = false;
    bool resignationSent_ = false; // through the current connection

    QString name_;
    QString friendName_; // last known
    QString problem_;
    QString textProblem_;
    QString endText_; // if the game has no end that the host has told
    int shownNumber_ = 0; // of the game on the board
    // Of its beginning, as in PGN. Both are in the stored seat as well, so a game is recognized after a restart.
    QString date_;
    QString time_;
    GameFile file_; // in which it is
    QString keptAs_;
    QString keepProblem_;
    QList<RoomStep> steps_;
    bool offered_ = false;
    std::optional<int> declinedAt_; // number of moves
    Times times_;
    QTimer clock_;
};
