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

void GameSession::setGame(core::Game game)
{
    if (!modified_) {
        replaceGame(std::move(game));
        return;
    }
    pending_ = std::move(game);
    emit replacementPendingChanged();
}

void GameSession::confirmReplacement()
{
    if (!pending_)
        return;
    core::Game game = *std::exchange(pending_, std::nullopt);
    emit replacementPendingChanged();
    replaceGame(std::move(game));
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

void GameSession::replaceGame(core::Game game)
{
    setModified(false);
    game_ = std::move(game);
    current_ = core::Game::kStart;
    moves_.show(game_);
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
    explore({move});
}

void GameSession::promote(const QString &piece)
{
    if (!promotion_)
        return;
    const std::string text = core::writeUci(*promotion_) + piece.toLower().toStdString();
    if (const auto move = core::readUci(board_.position(), text))
        explore({*move});
}

void GameSession::cancelPromotion()
{
    if (!promotion_)
        return;
    promotion_.reset();
    emit promotionSquareChanged();
}

void GameSession::exploreLine(const QStringList &moves)
{
    std::vector<core::Move> line;
    core::Position position = board_.position();
    for (const QString &text : moves) {
        const auto move = core::readUci(position, text.toStdString());
        if (!move)
            break;
        line.push_back(*move);
        position = *position.after(*move);
    }
    explore(line);
}

void GameSession::explore(const std::vector<core::Move> &line)
{
    std::optional<core::Game::NodeId> first;
    auto last = current_;
    bool added = false;
    for (const core::Move &move : line) {
        const std::size_t before = game_.node(last).children.size();
        const auto id = game_.explore(last, move);
        if (!id)
            break;
        added = added || game_.node(last).children.size() != before;
        last = *id;
        if (!first)
            first = id;
    }
    if (!first)
        return;
    if (added) {
        moves_.show(game_);
        setModified(true);
    }
    show(*first);
}

void GameSession::show(core::Game::NodeId id)
{
    const auto before = current_;
    current_ = id;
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
