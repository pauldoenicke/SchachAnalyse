// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/friend_game.h"

#include "analysis/game_analysis.h"
#include "friend/room_text.h"
#include "game/game_session.h"
#include "game/player.h"
#include "room/access/nickname.h"
#include "room/protocol/timing.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <utility>

using namespace std::chrono_literals;
using room::Participant;

namespace {

const auto kNameKey = QStringLiteral("friend/name");
// How long the host may need to notice that an old connection is gone, with some reserve
constexpr room::milliseconds kFullFor = 20s;
constexpr room::milliseconds kNextTry = 2s;
// The last messages, for example that the player has resigned, need a moment to get out.
constexpr auto kGoodbye = 500ms;

QString headerOf(const core::Game &game, core::Color color)
{
    const std::string_view name = game.header(color == core::Color::White ? "White" : "Black");
    return QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size()));
}

bool isSameGame(const core::Game &a, const core::Game &b)
{
    return std::ranges::equal(a.mainLine(), b.mainLine(), [&](core::Game::NodeId left, core::Game::NodeId right) {
        return a.node(left).move == b.node(right).move;
    }) && a.header("White") == b.header("White") && a.header("Black") == b.header("Black") && a.result() == b.result();
}

} // namespace

FriendGame::FriendGame(GameSession *session, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), session_(session), analysis_(analysis), name_(QSettings().value(kNameKey).toString())
{
    clock_.setInterval(100);
    connect(&clock_, &QTimer::timeout, this, &FriendGame::updateTimes);
}

FriendGame *FriendGame::create(QQmlEngine *engine, QJSEngine *)
{
    return new FriendGame(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"),
                          engine->singletonInstance<GameAnalysis *>("SchachAnalyse", "GameAnalysis"));
}

void FriendGame::start(RoomWays ways)
{
    ways_ = std::move(ways);
    // Shared by all windows of the app
    lock_ = std::make_unique<FriendGameLock>(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation), analysis_);
    foreground_ = std::make_unique<ForegroundWatch>(*ways_.time);
    nextTry_ = ways_.time->createAlarm([this] {
        if (!fullSince_)
            return; // The player has left in the meantime.
        createParticipant({participant_->access().secret});
        participant_->join(name_.trimmed());
    });
    connect(lock_.get(), &FriendGameLock::elsewhereChanged, this, &FriendGame::changed);
    // Another window may have crashed during a game, then this one takes its place.
    connect(lock_.get(), &FriendGameLock::refreshed, this, &FriendGame::resume);
    resume();
}

void FriendGame::resume()
{
    std::optional<StoredSeat> seat = lock_->leftSeat();
    if (!seat || way_ || !lock_->takeRoom())
        return;
    lock_->setPlaying(true);
    dropParticipant(); // of an earlier game that is over
    shownNumber_ = 0;
    isHost_ = seat->isHost;
    saved_ = seat;
    restored_ = std::move(seat);
    session_->beginLive([](const core::Move &) { });
    session_->showLive(restored_->game, std::nullopt);
    if (!isHost_) {
        begin(ways_.join(restored_->access.secret, *ways_.time), false);
        way_->start();
        createParticipant(restored_->access);
    }
    emit gameBegun();
    update();
}

FriendGame::State FriendGame::state() const
{
    if (!lock_ || lock_->isPlayingElsewhere())
        return lock_ ? Elsewhere : Lobby;
    if (isPlaying() && !game())
        return participant_ ? Returning : RoomLost;
    if (isPlaying())
        return Playing;
    if (game() || restored_)
        return Over;
    if (!way_)
        return Lobby;
    if (fullSince_)
        return Waiting;
    if (isHost_)
        return way_->isConnected() ? Waiting : answered_ ? Connecting : Inviting;
    if (!participant_ || participant_->state() == Participant::State::Connecting)
        return Answering;
    return participant_->state() == Participant::State::Invited && !joins_ ? Invited : Waiting;
}

void FriendGame::setName(const QString &name)
{
    if (name == name_)
        return;
    name_ = name;
    if (nameProblem().isEmpty())
        QSettings().setValue(kNameKey, name_.trimmed());
    emit nameChanged();
}

QString FriendGame::nameProblem() const
{
    if (name_.trimmed().isEmpty())
        return tr("Gib einen Spitznamen ein. Dein Freund sieht ihn neben dem Brett.");
    if (!room::isNickname(name_.trimmed()))
        return tr("Der Spitzname darf höchstens %1 Zeichen haben und keine unsichtbaren.").arg(room::kLongestNickname);
    return {};
}

QString FriendGame::friendName() const
{
    return friendName_.isEmpty() ? tr("Dein Freund") : friendName_;
}

QString FriendGame::timeControl() const
{
    if (isHost_)
        return timeControlText(terms_.timeControl);
    return participant_ && participant_->greeting() ? timeControlText(participant_->greeting()->timeControl) : QString();
}

bool FriendGame::hasFairPlayChecks() const
{
    return isHost_ ? terms_.fairPlayChecks
                   : participant_ && participant_->greeting() && participant_->greeting()->fairPlayChecks;
}

core::Color FriendGame::ownColor() const
{
    return game() ? game()->ownColor() : restored_ ? restored_->color : core::Color::White;
}

bool FriendGame::isOwnBlack() const
{
    return ownColor() == core::Color::Black;
}

bool FriendGame::isOwnTurn() const
{
    return game() && !game()->end() && room::lastPosition(game()->game()).sideToMove() == ownColor();
}

bool FriendGame::isConnected() const
{
    return participant_ && participant_->state() == Participant::State::Joined;
}

bool FriendGame::isFriendAway() const
{
    return participant_ && participant_->opponentAway();
}

bool FriendGame::isTakenOver() const
{
    return participant_ && participant_->isPlaying() && participant_->state() == Participant::State::Closed;
}

bool FriendGame::isDrawOffered() const
{
    return state() == Playing && game()->drawOffer() == ownColor();
}

bool FriendGame::offersFriendDraw() const
{
    return state() == Playing && game()->drawOffer() == room::otherColor(ownColor());
}

bool FriendGame::canClaimDraw() const
{
    return isConnected() && isPlaying() && isOwnTurn() && room::claimableDraw(game()->game());
}

QString FriendGame::resultText() const
{
    return state() == Over ? gameResultText(shownGame().result(), ownColor(), friendName()) : QString();
}

QString FriendGame::endText() const
{
    if (state() != Over)
        return {};
    if (game() && game()->end())
        return gameEndText(*game()->end(), game()->game().result(), ownColor(), friendName());
    return endText_;
}

bool FriendGame::hasMoves() const
{
    return shownGame().mainLine().size() > 1;
}

QStringList FriendGame::fairPlayHints() const
{
    return isFairPlayReported() ? fairPlayTexts(*participant_->fairPlayReport(), ownColor(), friendName()) : QStringList();
}

std::optional<room::PlayerState> FriendGame::friendState() const
{
    return isConnected() ? participant_->players()[1 - participant_->seat()] : std::nullopt;
}

bool FriendGame::isFriendPresent() const
{
    const std::optional<room::PlayerState> state = friendState();
    return state && !state->away;
}

bool FriendGame::wantsRematch() const
{
    const std::optional<room::PlayerState> own
        = isConnected() ? participant_->players()[participant_->seat()] : std::nullopt;
    return own && own->wantsRematch;
}

bool FriendGame::wantsFriendRematch() const
{
    const std::optional<room::PlayerState> state = friendState();
    return state && state->wantsRematch;
}

void FriendGame::refreshLock()
{
    if (lock_)
        lock_->refresh();
}

void FriendGame::createRoom(int seconds, int increment, Color color, bool fairPlayChecks)
{
    if (state() != Lobby || !nameProblem().isEmpty())
        return;
    room::RoomTerms terms{.fairPlayChecks = fairPlayChecks};
    if (seconds > 0)
        terms.timeControl = room::TimeControl{std::chrono::seconds(seconds), std::chrono::seconds(increment)};
    if (terms.timeControl && !room::isValid(*terms.timeControl))
        return;
    if (color != AnyColor)
        terms.firstColor = color == White ? room::ColorChoice::White : room::ColorChoice::Black;
    if (!begin(ways_.create(terms, *ways_.time), true))
        return;
    terms_ = terms;
    way_->start();
}

bool FriendGame::begin(std::unique_ptr<RoomWay> way, bool isHost)
{
    problem_.clear();
    textProblem_.clear();
    if (!lock_->takeRoom()) {
        problem_ = tr("In einem anderen Fenster ist schon ein Raum offen. Spiele dort oder schließe den Raum zuerst.");
        emit changed();
        return false;
    }
    way_ = std::move(way);
    isHost_ = isHost;
    answered_ = false;
    joins_ = false;
    connect(way_.get(), &RoomWay::changed, this, &FriendGame::update);
    connect(way_.get(), &RoomWay::found, this, &FriendGame::useSecret);
    connect(way_.get(), &RoomWay::failed, this, [this](const QString &problem) {
        problem_ = problem;
        answered_ = false;
        update();
    });
    clock_.start();
    return true;
}

void FriendGame::useSecret(const QByteArray &secret)
{
    // After an interruption, it is the same room.
    if (isPlaying())
        return;
    const bool isKnown = participant_ && participant_->state() != Participant::State::Closed
        && participant_->access().secret == secret;
    if (isKnown)
        return;
    joins_ = false;
    createParticipant({secret});
    if (isHost_)
        participant_->join(name_.trimmed());
    update();
}

void FriendGame::createParticipant(const room::Access &access)
{
    dropParticipant();
    const auto readApp = [this] {
        return room::AppStatus{.analysisLocked = analysis_->isLocked(),
                               .timesInBackground = foreground_->timesInBackground(),
                               .timeInBackground = foreground_->timeInBackground()};
    };
    participant_ = std::make_unique<Participant>([this] { return way_->dial(); }, access, readApp, *ways_.time);
    connect(participant_.get(), &Participant::changed, this, &FriendGame::update);
}

void FriendGame::enter(const QString &text)
{
    if (state() == Elsewhere || state() == RoomLost)
        return;
    textProblem_ = way_ ? way_->enter(text) : QString();
    if (way_ && textProblem_.isEmpty()) {
        problem_.clear();
        answered_ = isHost_;
    } else if (!way_ || (!isHost_ && !isPlaying() && !way_->isConnected())) {
        enterAnotherRoom(text);
    }
    emit textEntered();
    update();
}

// Nothing holds the player in the old one, if there is one at all.
void FriendGame::enterAnotherRoom(const QString &text)
{
    std::unique_ptr<RoomWay> way = ways_.join({}, *ways_.time);
    way->start();
    const QString problem = way->enter(text);
    if (!problem.isEmpty()) {
        // An existing room knows better what is wrong.
        textProblem_ = way_ ? textProblem_ : problem;
        return;
    }
    if (state() != Lobby)
        leave();
    begin(std::move(way), false);
}

void FriendGame::enterClipboard()
{
    enter(QGuiApplication::clipboard()->text());
}

void FriendGame::copyOutgoing() const
{
    QGuiApplication::clipboard()->setText(outgoing());
}

void FriendGame::renewInvitation()
{
    if (!way_ || !isHost_)
        return;
    problem_.clear();
    textProblem_.clear();
    answered_ = false;
    way_->renew();
    update();
}

void FriendGame::join()
{
    if (state() != Invited || !nameProblem().isEmpty())
        return;
    joins_ = true;
    participant_->join(name_.trimmed());
    update();
}

void FriendGame::resign()
{
    if (state() == Playing)
        participant_->resign();
}

void FriendGame::agreeToDraw()
{
    if (state() == Playing && !isDrawOffered())
        participant_->agreeToDraw();
}

void FriendGame::declineDraw()
{
    if (offersFriendDraw())
        participant_->declineDraw();
}

void FriendGame::claimDraw()
{
    if (canClaimDraw())
        participant_->claimDraw();
}

void FriendGame::agreeToRematch()
{
    if (state() == Over || state() == Waiting)
        participant_->agreeToRematch();
}

void FriendGame::takeOver()
{
    if (!isTakenOver())
        return;
    const room::Access access = participant_->access();
    StoredSeat seat{access, isHost_, ownColor(), shownGame()};
    createParticipant(access);
    restored_ = std::move(seat);
    update();
}

void FriendGame::leave()
{
    problem_.clear();
    textProblem_.clear();
    if (isPlaying()) {
        // The way back is gone afterwards, so the seat elsewhere has to be played or taken over.
        if (isTakenOver())
            return;
        endText_ = isHost_ && !participant_
            ? tr("Der Raum war in dieser App und wurde mit ihr geschlossen. Deshalb hat die Partie kein Ergebnis.")
            : tr("Du hast die Partie verlassen. Für %1 zählt sie als aufgegeben.").arg(friendName());
        if (participant_)
            participant_->leave(); // Ends in update().
        else
            handleEnd();
        emit changed();
        return;
    }
    dropParticipant();
    dropWay();
    restored_.reset();
    friendName_.clear();
    endText_.clear();
    shownNumber_ = 0;
    fullSince_.reset();
    session_->endLive();
    updateTimes();
    clock_.stop();
    emit changed();
}

void FriendGame::close()
{
    if (isPlaying())
        leave();
    if (!isPlaying())
        leave();
}

void FriendGame::openInAnalysis()
{
    if (state() != Over || !hasMoves())
        return;
    const core::Game game = shownGame();
    const bool isOnBoard = session_->isLive() ? session_->endLive() : isSameGame(session_->game(), game);
    if (!isOnBoard)
        session_->setGame(game);
    emit openedInAnalysis();
}

void FriendGame::dismissProblem()
{
    problem_.clear();
    emit changed();
}

// After everything that happens in the room. The lock comes first when a game begins, and last when it ends.
void FriendGame::update()
{
    if (participant_ && participant_->isPlaying()) {
        lock_->setPlaying(true);
        if (game())
            restored_.reset();
        StoredSeat seat{participant_->access(), isHost_, ownColor(), shownGame()};
        if (!saved_ || saved_->access.token != seat.access.token || !isSameGame(saved_->game, seat.game)) {
            lock_->storeSeat(seat);
            saved_ = std::move(seat);
        }
    }
    if (const std::optional<room::PlayerState> state = friendState())
        friendName_ = state->name;
    else if (friendName_.isEmpty() && (game() || restored_))
        friendName_ = headerOf(shownGame(), room::otherColor(ownColor()));
    if (way_ && way_->isConnected()) {
        answered_ = false;
        problem_.clear();
    }
    if (isConnected())
        fullSince_.reset();

    const bool isInterrupted = participant_ && participant_->state() == Participant::State::Interrupted;
    if (!isInterrupted)
        interruptedSince_.reset();
    else if (!interruptedSince_)
        interruptedSince_ = ways_.time->now();

    followDrawOffer();
    showGame();
    if (participant_ && !participant_->isPlaying())
        handleEnd();
    updateTimes();
    emit changed();
}

// Nobody plays any more in this window: the game is over, or the player is not in the room.
void FriendGame::handleEnd()
{
    if (restored_) {
        restored_->game.markAbandoned();
        showGame();
    }
    saved_.reset();
    lock_->setPlaying(false);
    if (!participant_ || participant_->state() != Participant::State::Closed)
        return;
    const std::optional<room::RoomProblem> problem = participant_->problem();
    if (problem == room::RoomProblem::RoomFull && triesAgain())
        return;
    fullSince_.reset();
    const bool hasGame = game() || (restored_ && restored_->game.mainLine().size() > 1);
    const bool isUnfinished = hasGame && !(game() && game()->end());
    if (problem) {
        const QString text = roomProblemText(*problem, isUnfinished);
        if (isUnfinished)
            endText_ = text;
        else if (problem != room::RoomProblem::NotConnected || problem_.isEmpty())
            problem_ = text; // Otherwise the way has already told why.
    }
    dropWay();
    if (!hasGame) {
        dropParticipant();
        restored_.reset();
        session_->endLive();
    }
}

// The room still counts the old connection of this app. It notices within a few seconds.
bool FriendGame::triesAgain()
{
    const room::milliseconds now = ways_.time->now();
    if (!fullSince_)
        fullSince_ = now;
    if (now - *fullSince_ >= kFullFor)
        return false;
    nextTry_->setAt(now + kNextTry);
    return true;
}

void FriendGame::showGame()
{
    if (!game()) {
        if (restored_)
            session_->showLive(restored_->game, std::nullopt);
        return;
    }
    const bool isRunning = participant_->isPlaying();
    if (game()->number() != shownNumber_) {
        shownNumber_ = game()->number();
        date_ = QDate::currentDate().toString(QStringLiteral("yyyy.MM.dd"));
        endText_.clear();
        session_->beginLive([this](const core::Move &move) { participant_->move(move); });
        emit gameBegun();
    }
    const bool canMove = isRunning && !isTakenOver();
    session_->showLive(shownGame(), canMove ? std::optional(ownColor()) : std::nullopt);
}

core::Game FriendGame::shownGame() const
{
    if (!game())
        return restored_ ? restored_->game : core::Game();
    core::Game shown = game()->game();
    if (!date_.isEmpty())
        shown.setHeader("Date", date_.toStdString());
    if (!participant_->isPlaying() && shown.result() == core::Result::Open)
        shown.markAbandoned();
    return shown;
}

void FriendGame::followDrawOffer()
{
    const int moves = game() ? room::movesPlayed(game()->game()) : 0;
    const bool offers = isDrawOffered();
    if (state() != Playing || offers || (declinedAt_ && moves > *declinedAt_))
        declinedAt_.reset();
    else if (offered_)
        declinedAt_ = moves;
    offered_ = offers;
}

void FriendGame::updateTimes()
{
    Times times;
    const State state = this->state();
    if (const std::optional<room::ClockTimes> left = participant_ ? participant_->clock() : std::nullopt) {
        const bool isRunning = state == Playing && room::movesPlayed(game()->game()) > 0;
        const core::Color toMove = room::lastPosition(game()->game()).sideToMove();
        times.white = liveClock((*left)[0], isRunning && toMove == core::Color::White);
        times.black = liveClock((*left)[1], isRunning && toMove == core::Color::Black);
    }
    if (way_ && way_->expires().isValid()) {
        const auto left = std::max(0ms, room::milliseconds(QDateTime::currentDateTimeUtc().msecsTo(way_->expires())));
        times.validFor = clockText(std::chrono::ceil<std::chrono::seconds>(left));
    }
    std::optional<room::milliseconds> away = participant_ ? participant_->opponentAway() : std::nullopt;
    if (interruptedSince_)
        away = ways_.time->now() - *interruptedSince_;
    if (away)
        times.waitsFor = clockText(std::chrono::ceil<std::chrono::seconds>(std::max(0ms, room::kAbsenceLimit - *away)));
    if (times == times_)
        return;
    times_ = times;
    emit timesChanged();
}

void FriendGame::dropParticipant()
{
    if (!participant_)
        return;
    participant_->disconnect(this);
    participant_->leave();
    // It may be just emitting the signal that led here.
    dropped_.push_back(std::move(participant_));
    QMetaObject::invokeMethod(this, [this] { dropped_.clear(); }, Qt::QueuedConnection);
}

void FriendGame::dropWay()
{
    lock_->leaveRoom();
    if (!way_)
        return;
    way_->disconnect(this);
    closing_.push_back(std::move(way_));
    QTimer::singleShot(kGoodbye, this, [this] {
        closing_.erase(closing_.begin());
        emit changed();
    });
}
