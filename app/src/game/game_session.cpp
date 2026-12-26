// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/game_session.h"

#include "core/notation/uci.h"
#include "game/move_text.h"

#include <algorithm>
#include <cstdlib>
#include <ranges>
#include <utility>

GameSession::GameSession(QObject *parent) : QObject(parent)
{
    moves_.show(game_);
}

void GameSession::setGame(core::Game game, GameFile file, bool isSaved)
{
    load({std::move(game), std::move(file), isSaved});
}

void GameSession::receiveGame(core::Game game)
{
    load({.game = std::move(game), .file = {}, .isSaved = false, .isReceived = true});
}

void GameSession::load(Replacement replacement)
{
    if (locked_ && (live_ || std::ranges::any_of(aside_, &Shown::isLive)))
        return; // Nothing takes the place of a running game against a friend.
    stay();
    if (!modified_ && covered_.empty()) {
        replace(std::move(replacement));
        return;
    }
    pending_ = std::move(replacement);
    intention_ = Load;
    emit replacementPendingChanged();
    goOn();
}

void GameSession::confirmReplacement()
{
    if (pending_)
        settle();
}

void GameSession::cancelReplacement()
{
    if (pending_)
        stay();
}

void GameSession::intend(Intention intention)
{
    stay();
    intention_ = intention;
    if (intention == Analyze) {
        givenUp_ = true; // The question is not about this one. It gets its own as soon as it would be lost.
        if (!covered_.empty())
            setAside();
    }
    goOn();
}

bool GameSession::mayQuit(bool goesOnElsewhere)
{
    if (!isQuitting()) {
        stay();
        intention_ = Quit;
    }
    if (goesOnElsewhere && live_)
        givenUp_ = true;
    return !ask(); // Again, because the user may have moved since the last decision.
}

void GameSession::settle()
{
    if (!asks_)
        return;
    givenUp_ = true;
    asks_ = false;
    emit asksChanged();
    goOn();
}

void GameSession::stay()
{
    if (intention_ == NoIntention)
        return;
    intention_ = NoIntention;
    asks_ = false;
    const bool wasPending = std::exchange(pending_, std::nullopt).has_value();
    givenUp_ = false;
    // The game from before comes back first, so that nobody sees the one below as the result, see goOn().
    if (!aside_.empty()) {
        covered_.push_back(take());
        while (aside_.size() > 1) {
            covered_.push_back(std::move(aside_.back()));
            aside_.pop_back();
        }
        for (Shown &below : covered_)
            below.isGivenUp = false;
        Shown first = std::move(aside_.front());
        aside_.clear();
        first.isGivenUp = false;
        switchTo(std::move(first));
    }
    emit asksChanged();
    if (wasPending) {
        emit replacementPendingChanged();
        emit replacementCancelled();
    }
}

bool GameSession::ask()
{
    while (!modified_ || givenUp_) {
        // The games below stay when the player leaves a room.
        if (covered_.empty() || intention_ == LeaveRoom)
            return false;
        setAside();
    }
    asks_ = true;
    emit asksChanged();
    emit asked();
    return true;
}

void GameSession::goOn()
{
    if (ask())
        return;
    const Intention intention = intention_;
    if (intention != Quit) // Otherwise the window still has to say goodbye, and mayQuit() is asked again.
        intention_ = NoIntention;
    if (intention == Load) {
        aside_.clear();
        Replacement replacement = *std::exchange(pending_, std::nullopt);
        // Only with the new game on the board, so that nobody sees a moment without either
        replace(std::move(replacement));
        emit replacementPendingChanged();
    } else if (intention == Analyze) {
        if (!aside_.empty()) {
            Shown first = std::move(aside_.front());
            aside_.clear();
            first.isLive = false;
            switchTo(std::move(first));
        }
        endLive();
    }
    emit settled(intention);
    if (intention != Quit)
        givenUp_ = false; // Whatever is on the board now, the decision was not about losing it later.
}

void GameSession::setAside()
{
    aside_.push_back(take());
    Shown below = std::move(covered_.back());
    covered_.pop_back();
    switchTo(std::move(below));
}

void GameSession::beginLive(std::function<void(const core::Move &)> play)
{
    stay();
    if (modified_ && !live_)
        covered_.push_back(take());
    playLive_ = std::move(play);
    liveSide_.reset();
    put({{.isFriendGame = true, .isLive = true}});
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

void GameSession::endLive()
{
    for (Shown &shown : aside_)
        shown.isLive = false;
    if (!live_)
        return;
    live_ = false;
    playLive_ = nullptr;
    liveSide_.reset();
    if ((!modified_ || givenUp_) && !covered_.empty()) {
        Shown below = std::move(covered_.back());
        covered_.pop_back();
        switchTo(std::move(below));
    } else {
        show(current_); // The pieces can be moved again.
    }
    emit liveChanged();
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

void GameSession::setSteered(bool steered)
{
    if (steered == steered_)
        return;
    steered_ = steered;
    drawing_.setFrozen(steered);
    board_.setMovable(isMovable());
    if (steered) {
        cancelPromotion();
        board_.select(-1);
    }
    emit steeredChanged();
}

bool GameSession::showShared(const MovePath &path, const QList<DrawnShape> &squares, const QList<DrawnShape> &arrows)
{
    if (locked_ || live_ || !path.leadsThrough(game_))
        return false;
    // The board stays steered all the while, so that nothing offers to move away in between.
    walk(path);
    board_.setMovable(isMovable());
    drawing_.replace(squares, arrows);
    return true;
}

bool GameSession::isMovable() const
{
    if (steered_)
        return false;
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
    givenUp_ = false; // The user has not decided about this state of the game.
    if (modified == modified_)
        return;
    modified_ = modified;
    emit modifiedChanged();
}

void GameSession::markSavedTo(const GameFile &file)
{
    file_ = file;
    modified_ = false;
    emit fileChanged();
    emit modifiedChanged();
}

GameSession::Shown GameSession::take()
{
    Shown shown{onBoard(), givenUp_};
    game_ = core::Game();
    file_ = {};
    return shown;
}

KeptGame GameSession::onBoard() const
{
    return {.game = game_, .file = file_, .current = current_, .lastPlayed = lastPlayed_, .isModified = modified_,
            .isFriendGame = isFriendGame_, .isReceived = isReceived_, .isLive = live_};
}

std::vector<KeptGame> GameSession::games() const
{
    // The order in which stay() puts them back
    std::vector<KeptGame> games(aside_.begin(), aside_.end());
    games.push_back(onBoard());
    games.insert(games.end(), covered_.rbegin(), covered_.rend());
    return games;
}

void GameSession::restore(std::vector<KeptGame> games)
{
    if (games.empty())
        return;
    std::optional<Shown> first;
    if (!live_) {
        first = Shown{std::move(games.front())};
        games.erase(games.begin());
    }
    for (KeptGame &kept : games | std::views::reverse) {
        // The app was closed just when the game ended, so it is on the board and here.
        const bool isOnBoard = live_ && kept.isFriendGame && !game_.header("Date").empty()
            && std::ranges::all_of(std::initializer_list<const char *>{"White", "Black", "Date", "Time"},
                                   [&](const char *name) { return kept.game.header(name) == game_.header(name); });
        if (kept.isModified && !isOnBoard)
            covered_.push_back({std::move(kept)});
    }
    for (Shown &shown : covered_)
        shown.isLive = false; // The room is gone.
    if (first) {
        first->isLive = false;
        put(std::move(*first));
    } else {
        emit coveredChanged();
    }
}

void GameSession::put(Shown shown)
{
    game_ = std::move(shown.game);
    file_ = std::move(shown.file);
    current_ = shown.current;
    lastPlayed_ = shown.lastPlayed;
    modified_ = shown.isModified;
    givenUp_ = shown.isGivenUp;
    isFriendGame_ = shown.isFriendGame;
    isReceived_ = shown.isReceived;
    const bool wasLive = std::exchange(live_, shown.isLive);
    moves_.show(game_);
    emit fileChanged();
    emit modifiedChanged();
    emit coveredChanged();
    if (live_ != wasLive)
        emit liveChanged();
    show(current_);
    emit gameChanged();
}

void GameSession::switchTo(Shown shown)
{
    switches_ = true;
    put(std::move(shown));
    switches_ = false;
}

void GameSession::replace(Replacement replacement)
{
    put({{.game = std::move(replacement.game), .file = std::move(replacement.file), .isModified = !replacement.isSaved,
          .isReceived = replacement.isReceived}});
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
    if (steered_)
        return;
    show(static_cast<core::Game::NodeId>(node));
}

void GameSession::goToStart()
{
    if (steered_)
        return;
    show(core::Game::kStart);
}

void GameSession::goBack()
{
    if (steered_)
        return;
    if (!atStart())
        show(game_.node(current_).parent);
}

void GameSession::goForward()
{
    if (steered_)
        return;
    if (!atEnd())
        show(game_.node(current_).children.front());
}

void GameSession::goToEnd()
{
    if (steered_)
        return;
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
    if (locked_ || steered_ || live_ || !path.leadsThrough(game_))
        return;
    walk(path);
}

void GameSession::walk(const MovePath &path)
{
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
    drawing_.replace({}, {});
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
