// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/game_session.h"

#include "core/notation/uci.h"
#include "game/move_text.h"

#include <cstdlib>
#include <utility>

GameSession::GameSession(QObject *parent) : QObject(parent)
{
    moves_.show(game_);
}

void GameSession::setGame(core::Game game, GameFile file, bool isFriendGame)
{
    if (live_ && locked_)
        return; // Nothing takes the place of a running game against a friend.
    if (live_ && !modified_)
        endLive(); // A game that it has covered may have unsaved moves.
    if (!modified_) {
        replaceGame({std::move(game), std::move(file), isFriendGame});
        return;
    }
    pending_ = {std::move(game), std::move(file), isFriendGame};
    emit replacementPendingChanged();
}

void GameSession::confirmReplacement()
{
    if (!pending_)
        return;
    Replacement replacement = *std::exchange(pending_, std::nullopt);
    emit replacementPendingChanged();
    if (live_ && !endLive()) {
        // The user has decided about the game against a friend, but not about the one below it.
        setGame(std::move(replacement.game), std::move(replacement.file), replacement.isFriendGame);
        return;
    }
    replaceGame(std::move(replacement));
}

void GameSession::cancelReplacement()
{
    if (!pending_)
        return;
    pending_.reset();
    emit replacementPendingChanged();
    emit replacementCancelled();
}

void GameSession::beginLive(std::function<void(const core::Move &)> play)
{
    if (modified_ && !live_)
        covered_ = {std::move(game_), std::move(file_), current_, lastPlayed_, isFriendGame_};
    playLive_ = std::move(play);
    liveSide_.reset();
    const bool wasLive = std::exchange(live_, true);
    replaceGame({core::Game(), {}, true});
    if (!wasLive)
        emit liveChanged();
}

void GameSession::showLive(core::Game game, std::optional<core::Color> side)
{
    if (!live_)
        return;
    const auto &before = game_.mainLine();
    const auto &after = game.mainLine();
    const bool ends = game.isFinished() != game_.isFinished() || game.result() != game_.result();
    const bool hasNews = ends || before.size() != after.size()
        || game.node(after.back()).move != game_.node(before.back()).move;
    const bool isSame = !hasNews && side == liveSide_;
    const bool follows = current_ == before.back();
    game_ = std::move(game);
    liveSide_ = side;
    if (hasNews)
        setModified(game_.mainLine().size() > 1); // Whatever was saved before is only a part of it.
    if (isSame)
        return; // A piece may be selected right now.
    moves_.show(game_);
    show(follows || !game_.contains(current_) ? game_.mainLine().back() : current_);
    if (ends)
        emit gameChanged();
}

bool GameSession::endLive()
{
    if (!live_)
        return true;
    live_ = false;
    playLive_ = nullptr;
    liveSide_.reset();
    std::optional<Covered> covered = std::exchange(covered_, std::nullopt);
    if (covered) {
        replaceGame({std::move(covered->game), std::move(covered->file), covered->isFriendGame});
        show(covered->lastPlayed);
        show(covered->current);
        setModified(true);
    } else {
        show(current_); // The pieces can be moved again.
    }
    emit liveChanged();
    return !covered;
}

void GameSession::setLocked(bool locked)
{
    locked_ = locked;
    board_.setMovable(isMovable());
    if (!isMovable()) {
        cancelPromotion();
        board_.select(-1);
    }
}

bool GameSession::isMovable() const
{
    if (!live_)
        return !locked_;
    return atEnd() && liveSide_ == game_.node(current_).position.sideToMove();
}

void GameSession::play(const core::Move &move)
{
    if (live_)
        playLive_(move);
    else
        explore({move}, 1);
}

void GameSession::setModified(bool modified)
{
    if (modified == modified_)
        return;
    modified_ = modified;
    emit modifiedChanged();
}

void GameSession::markSavedTo(const GameFile &file)
{
    setFile(file);
    setModified(false);
}

void GameSession::setFile(const GameFile &file)
{
    file_ = file;
    emit fileChanged();
}

void GameSession::replaceGame(Replacement replacement)
{
    game_ = std::move(replacement.game);
    current_ = core::Game::kStart;
    lastPlayed_ = core::Game::kStart;
    moves_.show(game_);
    isFriendGame_ = replacement.isFriendGame;
    setFile(replacement.file);
    setModified(isFriendGame_ && file_.url.isEmpty() && game_.mainLine().size() > 1);
    show(current_);
    emit gameChanged();
}

QString GameSession::lastMove() const
{
    if (atStart())
        return {};
    const core::Position &before = game_.node(game_.node(current_).parent).position;
    return QString::number(before.fullmoveNumber())
        + (before.sideToMove() == core::Color::White ? QStringLiteral(". ") : QStringLiteral("… ")) + moveText(game_, current_);
}

bool GameSession::whiteToMove() const
{
    return game_.node(current_).position.sideToMove() == core::Color::White;
}

void GameSession::newGame()
{
    setGame(core::Game());
}

void GameSession::goTo(int node)
{
    show(static_cast<core::Game::NodeId>(node));
}

void GameSession::goToStart()
{
    show(core::Game::kStart);
}

void GameSession::goBack()
{
    if (!atStart())
        show(game_.node(current_).parent);
}

void GameSession::goForward()
{
    if (!atEnd())
        show(game_.node(current_).children.front());
}

void GameSession::goToEnd()
{
    auto last = current_;
    while (!game_.node(last).children.empty())
        last = game_.node(last).children.front();
    show(last);
}

void GameSession::moveSelectedTo(int square)
{
    if (!board_.isTarget(square))
        return;
    const core::Move move{{static_cast<std::uint8_t>(board_.selected())}, {static_cast<std::uint8_t>(square)}};
    // Without a new piece, a pawn on the last rank is not a legal move.
    if (!board_.position().after(move)) {
        promotion_ = move;
        emit promotionSquareChanged();
        return;
    }
    play(move);
}

void GameSession::promote(const QString &piece)
{
    if (!promotion_)
        return;
    const std::string text = core::writeUci(*promotion_) + piece.toLower().toStdString();
    cancelPromotion();
    if (const auto move = core::readUci(board_.position(), text))
        play(*move);
}

void GameSession::cancelPromotion()
{
    if (!promotion_)
        return;
    promotion_.reset();
    emit promotionSquareChanged();
}

void GameSession::follow(const MovePath &path)
{
    if (locked_ || live_ || !path.leadsThrough(game_))
        return;
    const std::vector<core::Move> line = path.movesIn(game_);
    const auto origin = lastPlayed_;
    // First where the line begins, so that its first move can be followed with the eyes.
    if (path.node != currentNode())
        show(static_cast<core::Game::NodeId>(path.node));
    // The beginning of the line was only shown on the way.
    if (path.count > 0)
        lastPlayed_ = origin;
    explore(line, static_cast<std::size_t>(path.count));
}

void GameSession::explore(const std::vector<core::Move> &line, std::size_t shown)
{
    auto target = current_;
    auto last = current_;
    bool added = false;
    for (std::size_t index = 0; index < line.size(); ++index) {
        const std::size_t before = game_.node(last).children.size();
        const auto id = game_.explore(last, line[index]);
        if (!id)
            break;
        added = added || game_.node(last).children.size() != before;
        last = *id;
        if (index < shown)
            target = last;
    }
    if (added) {
        moves_.show(game_);
        setModified(true);
    }
    if (target != current_)
        show(target);
}

void GameSession::show(core::Game::NodeId id)
{
    const auto before = current_;
    current_ = id;
    if (id == core::Game::kStart || game_.node(id).played)
        lastPlayed_ = id;
    cancelPromotion();
    drawing_.clear();
    board_.setMovable(isMovable());
    board_.show(game_.node(id).position, game_.node(id).move);
    if (id != before)
        announceRelocations(before);
    emit positionChanged();
}

// Only a single step can be followed with the eyes. Everything else changes at once.
void GameSession::announceRelocations(core::Game::NodeId before)
{
    const bool forward = game_.node(current_).parent == before && current_ != core::Game::kStart;
    const bool back = game_.node(before).parent == current_ && before != core::Game::kStart;
    if (!forward && !back)
        return;
    const core::Move &move = *game_.node(forward ? current_ : before).move;
    const auto relocate = [&](core::Square from, core::Square to) {
        emit board_.relocated(forward ? from.index : to.index, forward ? to.index : from.index);
    };
    relocate(move.from, move.to);

    const core::Position &origin = game_.node(forward ? before : current_).position;
    const int distance = move.to.file() - move.from.file();
    if (origin.pieceAt(move.from)->type == core::PieceType::King && std::abs(distance) == 2) {
        const int rank = move.from.rank();
        relocate(core::Square::at(distance > 0 ? 7 : 0, rank), core::Square::at(distance > 0 ? 5 : 3, rank));
    }
}
