// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "board/board_drawing.h"
#include "board/board_model.h"
#include "core/game/game.h"
#include "game/game_file.h"
#include "game/move_list_model.h"
#include "game/move_path.h"
#include "game/player.h"

#include <QObject>
#include <QQmlEngine>

#include <functional>
#include <optional>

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
    // A new game waits because the user has to decide about those moves.
    Q_PROPERTY(bool replacementPending READ isReplacementPending NOTIFY replacementPendingChanged FINAL)
    // Where the game comes from or was saved to, empty if there is no such file
    Q_PROPERTY(QString fileName READ fileName NOTIFY fileChanged FINAL)
    // The file holds nothing but this game, so saving can replace it.
    Q_PROPERTY(bool ownsFile READ ownsFile NOTIFY fileChanged FINAL)
    // A game against a friend is on the board, or was until its end.
    Q_PROPERTY(bool live READ isLive NOTIFY liveChanged FINAL)
    // It covers another one with unsaved moves, which comes back afterwards.
    Q_PROPERTY(bool coversMoves READ coversMoves NOTIFY liveChanged FINAL)
    Q_PROPERTY(BoardModel *board READ board CONSTANT FINAL)
    Q_PROPERTY(BoardDrawing *drawing READ drawing CONSTANT FINAL)
    Q_PROPERTY(MoveListModel *moves READ moves CONSTANT FINAL)

public:
    explicit GameSession(QObject *parent = nullptr);

    const core::Game &game() const { return game_; }
    // Replaces the game and shows its start. Every way to load a game ends here. The file belongs to the game: both
    // wait together, and both change together.
    // If unsaved moves would be lost, this waits for confirmReplacement() or cancelReplacement().
    // isFriendGame means that it was played with this app, so without a file it is unsaved.
    void setGame(core::Game game, GameFile file = {}, bool isFriendGame = false);

    bool isLive() const { return live_; }
    bool coversMoves() const { return covered_.has_value(); }
    // Puts an empty game against a friend on the board. If there are unsaved moves, their game is kept until endLive().
    // An earlier game against a friend that is still live is replaced without a question.
    void beginLive(std::function<void(const core::Move &)> play);
    // Its state after every change. Whoever has paged back stays there. side may move at the end of the game, empty
    // for nobody.
    void showLive(core::Game game, std::optional<core::Color> side);
    // It becomes a game like any other. Returns false if the one with the unsaved moves came back instead.
    bool endLive();
    // For games against a friend, also in another window: no moves can be tried out. Set by GameAnalysis::setLocked().
    void setLocked(bool locked);

    bool isModified() const { return modified_; }
    bool isOnlyHere() const { return modified_ && isFriendGame_ && file_.url.isEmpty(); }
    bool isReplacementPending() const { return pending_.has_value(); }
    GameFile pendingFile() const { return pending_ ? pending_->file : GameFile(); }

    const GameFile &file() const { return file_; }
    QString fileName() const { return file_.url.fileName(); }
    bool ownsFile() const { return !file_.url.isEmpty() && file_.obstacle.isEmpty(); }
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

    Q_INVOKABLE void newGame();
    Q_INVOKABLE void confirmReplacement();
    Q_INVOKABLE void cancelReplacement();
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
    Q_INVOKABLE void returnToGame() { show(lastPlayed_); }

signals:
    void gameChanged();
    void replacementCancelled();
    void modifiedChanged();
    void replacementPendingChanged();
    void fileChanged();
    void liveChanged();
    void positionChanged();
    void promotionSquareChanged();

private:
    struct Replacement {
        core::Game game;
        GameFile file;
        bool isFriendGame = false;
    };

    // The game that a game against a friend covers
    struct Covered {
        core::Game game;
        GameFile file;
        core::Game::NodeId current;
        core::Game::NodeId lastPlayed;
        bool isFriendGame;
    };

    void replaceGame(Replacement replacement);
    // The user has moved a piece on the board.
    void play(const core::Move &move);
    bool isMovable() const;
    void setFile(const GameFile &file);
    void setModified(bool modified);
    // Shows the position after so many moves of the line.
    void explore(const std::vector<core::Move> &line, std::size_t shown);
    void show(core::Game::NodeId id);
    void announceRelocations(core::Game::NodeId before);

    core::Game game_;
    std::optional<Replacement> pending_;
    bool modified_ = false;
    GameFile file_;
    bool isFriendGame_ = false;
    core::Game::NodeId current_ = core::Game::kStart;
    core::Game::NodeId lastPlayed_ = core::Game::kStart;
    std::optional<core::Move> promotion_;
    bool locked_ = false;
    bool live_ = false;
    std::function<void(const core::Move &)> playLive_;
    std::optional<core::Color> liveSide_;
    std::optional<Covered> covered_;
    BoardModel board_;
    BoardDrawing drawing_;
    MoveListModel moves_;
};
