// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "board/board_drawing.h"
#include "board/board_model.h"
#include "core/game/game.h"
#include "game/game_file.h"
#include "game/kept_game.h"
#include "game/move_list_model.h"
#include "game/move_path.h"
#include "game/player.h"

#include <QObject>
#include <QQmlEngine>

#include <functional>
#include <optional>
#include <vector>

// The game on the board: which position is shown, and moves tried out by the user.
//
// A game against a friend is shown here as well. Then moves go to whoever plays the game instead of being tried out.
class GameSession : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(int currentNode READ currentNode NOTIFY positionChanged FINAL)
    // Position of the game that was shown last. The same as currentNode, except among moves tried out
    Q_PROPERTY(int lastPlayedNode READ lastPlayedNode NOTIFY positionChanged FINAL)
    Q_PROPERTY(bool atStart READ atStart NOTIFY positionChanged FINAL)
    Q_PROPERTY(bool atEnd READ atEnd NOTIFY positionChanged FINAL)
    // Move that led to the shown position, with its number, for example 6… Sf6. Empty at the start
    Q_PROPERTY(QString lastMove READ lastMove NOTIFY positionChanged FINAL)
    Q_PROPERTY(bool whiteToMove READ whiteToMove NOTIFY positionChanged FINAL)
    Q_PROPERTY(Player white READ white NOTIFY positionChanged FINAL)
    Q_PROPERTY(Player black READ black NOTIFY positionChanged FINAL)
    Q_PROPERTY(int promotionSquare READ promotionSquare NOTIFY promotionSquareChanged FINAL)
    // Moves by the user, or a game against a friend, that are not saved yet
    Q_PROPERTY(bool modified READ isModified NOTIFY modifiedChanged FINAL)
    // The game on the board was played against a friend with this app and is in no file.
    Q_PROPERTY(bool onlyHere READ isOnlyHere NOTIFY modifiedChanged FINAL)
    // A game from the friend's app, see receiveGame(), that is in no file yet
    Q_PROPERTY(bool received READ isReceived NOTIFY modifiedChanged FINAL)
    // The user has to decide about the game on the board, because it would be lost: settle() or stay().
    Q_PROPERTY(bool asks READ isAsking NOTIFY asksChanged FINAL)
    // That is because the app shall close.
    Q_PROPERTY(bool quitting READ isQuitting NOTIFY asksChanged FINAL)
    // A new game waits for these decisions.
    Q_PROPERTY(bool replacementPending READ isReplacementPending NOTIFY replacementPendingChanged FINAL)
    // Where the game comes from or was saved to, empty if there is no such file
    Q_PROPERTY(QString fileName READ fileName NOTIFY fileChanged FINAL)
    // It can be read and written again. Phones only lend a file, then there is nothing but its name.
    Q_PROPERTY(bool hasFile READ hasFile NOTIFY fileChanged FINAL)
    // The file holds nothing but this game, so saving can replace it.
    Q_PROPERTY(bool ownsFile READ ownsFile NOTIFY fileChanged FINAL)
    // A game against a friend is on the board, or was until its end.
    Q_PROPERTY(bool live READ isLive NOTIFY liveChanged FINAL)
    // Others with unsaved moves wait below the game on the board.
    Q_PROPERTY(bool coversMoves READ coversMoves NOTIFY coveredChanged FINAL)
    // In a presentation, the board follows the other app: the user can neither go through the game nor try out moves.
    Q_PROPERTY(bool steered READ isSteered NOTIFY steeredChanged FINAL)
    Q_PROPERTY(BoardModel *board READ board CONSTANT FINAL)
    Q_PROPERTY(BoardDrawing *drawing READ drawing CONSTANT FINAL)
    Q_PROPERTY(MoveListModel *moves READ moves CONSTANT FINAL)

public:
    // What the user wants to do, and what may wait for decisions about unsaved games
    enum Intention { NoIntention, Load, Analyze, LeaveRoom, Quit };
    Q_ENUM(Intention)

    explicit GameSession(QObject *parent = nullptr);

    const core::Game &game() const { return game_; }
    // Replaces the game and shows its start. Every way to load a game ends here. The file belongs to the game: both
    // wait together, and both change together.
    // If unsaved games would be lost, this waits for the decisions about them. A game that is saved nowhere, for
    // example one that was received from a presentation, is unsaved from the beginning.
    void setGame(core::Game game, GameFile file = {}, bool isSaved = true);
    // From the app of a friend, so it is in no file. Unsaved moves on the board are asked about first.
    void receiveGame(core::Game game);

    // Every game that is here, as if nothing was being decided: first the one on the board, then those below it.
    std::vector<KeptGame> games() const;
    // Puts back what games() has returned when the app was closed. If a game against a friend is already on the board,
    // it stays there, and only unsaved ones wait below it, as if they had been there before.
    void restore(std::vector<KeptGame> games);

    bool isLive() const { return live_; }
    bool coversMoves() const { return !covered_.empty(); }
    // Puts an empty game against a friend on the board. An unsaved one that is there waits below it. Only an earlier
    // game against a friend that is still live is replaced without a question, as before a rematch.
    void beginLive(std::function<void(const core::Move &)> play);
    // Its state after every change. Whoever has paged back stays there. side may move at the end of the game, empty
    // for nobody.
    void showLive(core::Game game, std::optional<core::Color> side);
    // It becomes a game like any other. If nothing is lost with it, the unsaved one below comes back instead.
    void endLive();
    // For games against a friend, also in another window: no moves can be tried out. Set by GameAnalysis::setLocked().
    void setLocked(bool locked);

    bool isSteered() const { return steered_; }
    void setSteered(bool steered);
    // Shows where the path leads, with these shapes on the board, also while steered. Moves that are not in the game
    // yet are added as moves tried out. Returns false if the path does not lead through the game.
    bool showShared(const MovePath &path, const QList<DrawnShape> &squares, const QList<DrawnShape> &arrows);

    bool isModified() const { return modified_; }
    bool isOnlyHere() const { return modified_ && isFriendGame_ && file_.url.isEmpty(); }
    bool isReceived() const { return modified_ && isReceived_ && file_.url.isEmpty(); }
    bool isAsking() const { return asks_; }
    bool isQuitting() const { return intention_ == Quit; }
    // Until settled(): the board may still change.
    bool isSettling() const { return intention_ != NoIntention; }
    bool isReplacementPending() const { return pending_.has_value(); }
    GameFile pendingFile() const { return pending_ ? pending_->file : GameFile(); }

    const GameFile &file() const { return file_; }
    QString fileName() const { return file_.name.isEmpty() ? file_.url.fileName() : file_.name; }
    bool hasFile() const { return !file_.url.isEmpty(); }
    bool ownsFile() const { return hasFile() && file_.obstacle.isEmpty(); }
    // The game is in this file now.
    void markSavedTo(const GameFile &file);

    int currentNode() const { return static_cast<int>(current_); }
    int lastPlayedNode() const { return static_cast<int>(lastPlayed_); }
    bool atStart() const { return current_ == core::Game::kStart; }
    bool atEnd() const { return game_.node(current_).children.empty(); }
    QString lastMove() const;
    bool whiteToMove() const;
    Player white() const { return playerAt(game_, current_, core::Color::White); }
    Player black() const { return playerAt(game_, current_, core::Color::Black); }
    // Square on which a pawn waits for its new piece, otherwise -1
    int promotionSquare() const { return promotion_ ? promotion_->to.index : -1; }
    BoardModel *board() { return &board_; }
    BoardDrawing *drawing() { return &drawing_; }
    MoveListModel *moves() { return &moves_; }

    // gameChanged() only means that another one of the unsaved games is on the board right now.
    bool isSwitching() const { return switches_; }

    Q_INVOKABLE void newGame();
    // Analyze: the live game becomes one like any other, and those below it end. LeaveRoom: it disappears.
    // The games that would be lost come on the board one after the other, each with asked(). At the end there is
    // settled(), which may be at once. A later intention takes the place of an earlier one.
    Q_INVOKABLE void intend(GameSession::Intention intention);
    // The same for closing the app. Returns true once everything is decided. A live game can go on elsewhere, then
    // it is not lost.
    Q_INVOKABLE bool mayQuit(bool goesOnElsewhere = false);
    // The user has saved the game on the board or given it up.
    Q_INVOKABLE void settle();
    // Nothing happens, and every game is where it was, also those that were already given up.
    Q_INVOKABLE void stay();
    void confirmReplacement();
    void cancelReplacement();
    Q_INVOKABLE void markSaved() { setModified(false); }
    Q_INVOKABLE void goTo(int node);
    Q_INVOKABLE void goToStart();
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void goForward();
    Q_INVOKABLE void goToEnd();

    // Moves the selected piece. Does nothing if the move is not legal. A promotion waits for promote().
    Q_INVOKABLE void moveSelectedTo(int square);
    // piece: letter Q, R, B or N
    Q_INVOKABLE void promote(const QString &piece);
    Q_INVOKABLE void cancelPromotion();
    // Adds a line of moves in UCI notation as moves tried out, and shows the first one.
    Q_INVOKABLE void exploreLine(const QStringList &moves) { follow({currentNode(), moves, 1}); }
    // Adds the whole line in the same way and shows the position that the path leads to.
    Q_INVOKABLE void follow(const MovePath &path);
    // Leads from moves tried out to lastPlayedNode.
    Q_INVOKABLE void returnToGame()
    {
        if (!steered_)
            show(lastPlayed_);
    }

signals:
    void gameChanged();
    void replacementCancelled();
    void modifiedChanged();
    void replacementPendingChanged();
    void asksChanged();
    void asked();
    void settled(GameSession::Intention intention);
    void coveredChanged();
    void fileChanged();
    void liveChanged();
    void positionChanged();
    void promotionSquareChanged();
    void steeredChanged();

private:
    struct Replacement {
        core::Game game;
        GameFile file;
        bool isSaved = true;
        bool isReceived = false;
    };

    // Everything about a game that is on the board or comes back there
    struct Shown : KeptGame {
        bool isGivenUp = false;
    };

    KeptGame onBoard() const;
    Shown take();
    void put(Shown shown);
    // Puts the next game that would be lost on the board. Returns false if there is none.
    bool ask();
    void goOn();
    // The game below comes on the board, and what is there is set aside until the intention ends.
    void setAside();
    void switchTo(Shown shown);
    void replace(Replacement replacement);
    // follow() without asking whether the user may
    void walk(const MovePath &path);
    void load(Replacement replacement);
    // The user has moved a piece on the board.
    void play(const core::Move &move);
    bool isMovable() const;
    void setModified(bool modified);
    // Shows the position after so many moves of the line.
    void explore(const std::vector<core::Move> &line, std::size_t shown);
    void show(core::Game::NodeId id);
    void announceRelocations(core::Game::NodeId before);

    core::Game game_;
    std::optional<Replacement> pending_;
    Intention intention_ = NoIntention;
    bool asks_ = false;
    bool switches_ = false;
    std::vector<Shown> covered_; // The last one is directly below the board.
    std::vector<Shown> aside_; // The first one was on the board.
    bool modified_ = false;
    bool givenUp_ = false; // for the current intention
    GameFile file_;
    bool isFriendGame_ = false;
    bool isReceived_ = false;
    core::Game::NodeId current_ = core::Game::kStart;
    core::Game::NodeId lastPlayed_ = core::Game::kStart;
    std::optional<core::Move> promotion_;
    bool locked_ = false;
    bool steered_ = false;
    bool live_ = false;
    std::function<void(const core::Move &)> playLive_;
    std::optional<core::Color> liveSide_;
    BoardModel board_;
    BoardDrawing drawing_;
    MoveListModel moves_;
};
