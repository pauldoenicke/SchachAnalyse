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

void GameSession::setGame(core::Game game, GameFile file)
{
    if (!modified_) {
        replaceGame({std::move(game), std::move(file)});
        return;
    }
    pending_ = {std::move(game), std::move(file)};
    emit replacementPendingChanged();
}

void GameSession::confirmReplacement()
{
    if (!pending_)
        return;
    Replacement replacement = *std::exchange(pending_, std::nullopt);
    emit replacementPendingChanged();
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
    setModified(false);
    game_ = std::move(replacement.game);
    current_ = core::Game::kStart;
    lastPlayed_ = core::Game::kStart;
    moves_.show(game_);
    setFile(replacement.file);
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
    explore({move}, 1);
}

void GameSession::promote(const QString &piece)
{
    if (!promotion_)
        return;
    const std::string text = core::writeUci(*promotion_) + piece.toLower().toStdString();
    if (const auto move = core::readUci(board_.position(), text))
        explore({*move}, 1);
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
    if (!path.leadsThrough(game_))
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
