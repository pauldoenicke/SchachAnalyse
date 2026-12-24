// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "board/board_drawing.h"
#include "board/board_model.h"
#include "core/game/game.h"
#include "game/move_list_model.h"
#include "game/move_path.h"
#include "game/player.h"

#include <QObject>
#include <QQmlEngine>
#include <QUrl>

#include <optional>

// The game on the board: which position is shown, and moves tried out by the user.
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
    // Moves by the user that are not saved yet
    Q_PROPERTY(bool modified READ isModified NOTIFY modifiedChanged FINAL)
    // A new game waits because the user has to decide about those moves.
    Q_PROPERTY(bool replacementPending READ isReplacementPending NOTIFY replacementPendingChanged FINAL)
    // The file that holds exactly this game, empty if there is none. Saving may replace its content.
    Q_PROPERTY(QUrl file READ file NOTIFY fileChanged FINAL)
    Q_PROPERTY(QString fileName READ fileName NOTIFY fileChanged FINAL)
    Q_PROPERTY(BoardModel *board READ board CONSTANT FINAL)
    Q_PROPERTY(BoardDrawing *drawing READ drawing CONSTANT FINAL)
    Q_PROPERTY(MoveListModel *moves READ moves CONSTANT FINAL)

public:
    explicit GameSession(QObject *parent = nullptr);

    const core::Game &game() const { return game_; }
    // Replaces the game and shows its start. Every way to load a game ends here.
    // If unsaved moves would be lost, this waits for confirmReplacement() or cancelReplacement().
    void setGame(core::Game game);

    bool isModified() const { return modified_; }
    bool isReplacementPending() const { return pending_.has_value(); }

    QUrl file() const { return file_; }
    QString fileName() const { return file_.fileName(); }
    // Another game takes this back.
    void setFile(const QUrl &file);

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
    void positionChanged();
    void promotionSquareChanged();

private:
    void replaceGame(core::Game game);
    void setModified(bool modified);
    // Shows the position after so many moves of the line.
    void explore(const std::vector<core::Move> &line, std::size_t shown);
    void show(core::Game::NodeId id);
    void announceRelocations(core::Game::NodeId before);

    core::Game game_;
    std::optional<core::Game> pending_;
    bool modified_ = false;
    QUrl file_;
    core::Game::NodeId current_ = core::Game::kStart;
    core::Game::NodeId lastPlayed_ = core::Game::kStart;
    std::optional<core::Move> promotion_;
    BoardModel board_;
    BoardDrawing drawing_;
    MoveListModel moves_;
};
