// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/friend_game.h"

#include "analysis/game_analysis.h"
#include "friend/room_text.h"
#include "game/game_session.h"
#include "game/player.h"
#include "room/access/nickname.h"
#include "room/presentation/presented_game.h"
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

QString headerOf(const core::Game &game, const char *header)
{
    const std::string_view text = game.header(header);
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QString nameOf(const core::Game &game, core::Color color)
{
    return headerOf(game, color == core::Color::White ? "White" : "Black");
}

bool isSameGame(const core::Game &a, const core::Game &b)
{
    return std::ranges::equal(a.mainLine(), b.mainLine(), [&](core::Game::NodeId left, core::Game::NodeId right) {
        return a.node(left).move == b.node(right).move;
    }) && a.result() == b.result() && std::ranges::all_of(std::initializer_list<const char *>{"White", "Black", "Date", "Time"},
                                                          [&](const char *name) { return a.header(name) == b.header(name); });
}

} // namespace

FriendGame::FriendGame(GameSession *session, GameAnalysis *analysis, FriendGameArchive *archive, QObject *parent)
    : QObject(parent), session_(session), analysis_(analysis), archive_(archive),
      name_(QSettings().value(kNameKey).toString())
{
    clock_.setInterval(100);
    connect(&clock_, &QTimer::timeout, this, &FriendGame::updateTimes);
    connect(session_, &GameSession::fileChanged, this, &FriendGame::noteFile);
    // presentProblem depends on them.
    connect(session_, &GameSession::gameChanged, this, &FriendGame::changed);
    connect(analysis_, &GameAnalysis::lockedChanged, this, &FriendGame::changed);
    // The guest would not see the presented game. Other games may be cancelled as usual.
    connect(session_, &GameSession::replacementCancelled, this, [this] {
        if (std::exchange(waitsForPresentedGame_, false) && isPresentationRoom() && !isHost_)
            leave();
    });
    connect(session_, &GameSession::gameChanged, this, [this] {
        if (!session_->isReplacementPending())
            waitsForPresentedGame_ = false;
    });
}

FriendGame *FriendGame::create(QQmlEngine *engine, QJSEngine *)
{
    return new FriendGame(engine->singletonInstance<GameSession *>("OwlMate", "GameSession"),
                          engine->singletonInstance<GameAnalysis *>("OwlMate", "GameAnalysis"),
                          engine->singletonInstance<FriendGameArchive *>("OwlMate", "FriendGameArchive"));
}

void FriendGame::start(RoomWays ways, bool isAlone)
{
    ways_ = std::move(ways);
    // Shared by all windows of the app
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (isAlone)
        FriendGameLock::forgetOthers(folder);
    lock_ = std::make_unique<FriendGameLock>(folder, analysis_);
    foreground_ = std::make_unique<ForegroundWatch>(*ways_.time);
    nextTry_ = ways_.time->createAlarm([this] {
        if (!fullSince_)
            return; // The player has left in the meantime.
        createParticipant({participant_->access().secret});
        participant_->join(name_.trimmed());
    });
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        // Other states are common on the desktop and mean nothing, for example another window in front.
        if (state == Qt::ApplicationSuspended || state == Qt::ApplicationHidden)
            wasStopped_ = true;
        else if (state == Qt::ApplicationActive && std::exchange(wasStopped_, false))
            wakeUp();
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
    friendName_.clear();
    forgetGame();
    resigns_ = seat->resigns;
    date_ = headerOf(seat->game, "Date");
    time_ = headerOf(seat->game, "Time");
    isHost_ = seat->isHost;
    saved_ = seat;
    restored_ = std::move(seat);
    session_->endLive(); // That earlier game may be unsaved. Then it waits below this one.
    session_->beginLive([](const core::Move &) { });
    session_->showLive(restored_->game, std::nullopt);
    if (!isHost_) {
        // Nothing may speak against it any more: the seat is stored, this window has the room, and the lock is set.
        useWay(ways_.join(restored_->access.secret, *ways_.time), false);
        way_->start();
        createParticipant(restored_->access);
    }
    emit gameBegun();
    update();
}

// Otherwise the timers of the connection would only go on where they have stopped, up to a minute later.
void FriendGame::wakeUp()
{
    ways_.time->wakeUp();
    if (way_)
        way_->wakeUp();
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

bool FriendGame::isPresentationRoom() const
{
    if (participant_ && participant_->greeting())
        return participant_->isPresentationRoom();
    return isHost_ && way_ && !terms_.presentedGame.isEmpty();
}

std::optional<room::PresentationInfo> FriendGame::presentationInfo() const
{
    if (participant_ && participant_->greeting())
        return participant_->greeting()->presentation;
    if (!isPresentationRoom())
        return std::nullopt;
    const std::optional<core::Game> game = room::readPresentedGame(terms_.presentedGame);
    return game ? std::optional(room::presentationInfo(*game)) : std::nullopt;
}

QString FriendGame::presentedPlayers() const
{
    const std::optional<room::PresentationInfo> info = presentationInfo();
    return info ? presentedPlayersText(*info) : QString();
}

QString FriendGame::presentedDetails() const
{
    const std::optional<room::PresentationInfo> info = presentationInfo();
    return info ? presentedDetailsText(*info) : QString();
}

QString FriendGame::presentProblem() const
{
    if (isPlaying() || analysis_->isLocked() || state() == Elsewhere)
        return tr("Während einer Partie gegen einen Freund kannst du nicht präsentieren. Nach ihrem Ende geht es wieder.");
    if (state() != Lobby)
        return tr("Verlasse zuerst den Raum, dann kannst du eine Partie präsentieren.");
    if (!session_->game().isFinished())
        return tr("Präsentieren lässt sich nur eine beendete Partie. Offene Partien und einzelne Stellungen gehen nicht.");
    if (!room::writePresentedGame(session_->game()))
        return tr("Die Partie ist zu lang, um sie zu präsentieren.");
    return {};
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

QString FriendGame::copyAction() const
{
    const auto step = std::ranges::find(steps_, RoomStep::PassOn, &RoomStep::kind);
    return step == steps_.cend() ? QString() : step->action;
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
    if (asksFirst([=, this] { createRoom(seconds, increment, color, fairPlayChecks); }))
        return;
    if (!begin(ways_.create(terms, *ways_.time), true, true))
        return;
    terms_ = terms;
    way_->start();
}

void FriendGame::present()
{
    problem_ = presentProblem();
    if (problem_.isEmpty() && nameProblem().isEmpty()) {
        const room::RoomTerms terms{.fairPlayChecks = false, .presentedGame = *room::writePresentedGame(session_->game())};
        if (begin(ways_.create(terms, *ways_.time), true, false)) {
            terms_ = terms;
            way_->start();
        }
    }
    emit changed();
}

bool FriendGame::asksFirst(std::function<void()> next)
{
    if (archive_->isDecided())
        return false;
    undecided_ = std::move(next);
    emit changed();
    return true;
}

void FriendGame::decide(bool keepsGames)
{
    if (!undecided_)
        return;
    archive_->setEnabled(keepsGames);
    const auto next = std::exchange(undecided_, nullptr);
    emit changed();
    next();
}

void FriendGame::cancelDecision()
{
    undecided_ = nullptr;
    emit changed();
}

bool FriendGame::begin(std::unique_ptr<RoomWay> way, bool isHost, bool storesSeat)
{
    problem_.clear();
    textProblem_.clear();
    // Without a place for the lock, other windows would not know about the game.
    if (!lock_->isUsable())
        problem_ = tr("Die App darf in ihrem Datenordner nichts speichern, deshalb kann sie andere Fenster während der Partie nicht sperren. Prüfe die Rechte und den freien Speicher von „%1“.")
                       .arg(lock_->folder());
    else if (storesSeat && !lock_->canStoreSeat())
        problem_ = seatProblem();
    else if (!lock_->takeRoom())
        problem_ = tr("In einem anderen Fenster ist schon ein Raum offen. Spiele dort oder schließe den Raum zuerst.");
    if (!problem_.isEmpty()) {
        emit changed();
        return false;
    }
    useWay(std::move(way), isHost);
    return true;
}

void FriendGame::useWay(std::unique_ptr<RoomWay> way, bool isHost)
{
    way_ = std::move(way);
    isHost_ = isHost;
    answered_ = false;
    joins_ = false;
    presentedGameShown_ = false;
    presentationAsked_ = false;
    waitsForPresentedGame_ = false;
    connect(way_.get(), &RoomWay::changed, this, &FriendGame::update);
    connect(way_.get(), &RoomWay::found, this, &FriendGame::useSecret);
    connect(way_.get(), &RoomWay::failed, this, [this](const QString &problem) {
        problem_ = problem;
        answered_ = false;
        update();
    });
    clock_.start();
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
    if (state() == Elsewhere)
        return;
    if (state() == RoomLost) {
        textProblem_ = tr("Beende zuerst deine unterbrochene Partie. Danach kannst du die Einladung annehmen.");
        emit textEntered();
        emit changed();
        return;
    }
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
    if (session_->coversMoves() && session_->isModified()) {
        textProblem_ = tr("Deine letzte Partie ist noch nicht gespeichert. Speichere sie oder verlasse zuerst den Raum, dann kannst du die Einladung annehmen.");
        return;
    }
    if (asksFirst([this, text] { enter(text); }))
        return;
    if (state() != Lobby)
        leave();
    // Only the room tells whether it is for a game, so join() asks for the space for a seat.
    begin(std::move(way), false, false);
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
    if (!canRenew())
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
    // Only possible with a game in another window, which would have to end first
    if (analysis_->isLocked()) {
        problem_ = presentProblem();
        emit changed();
        return;
    }
    // The invitation may be open for a long time already.
    if (!isPresentationRoom() && !lock_->canStoreSeat()) {
        problem_ = seatProblem();
        emit changed();
        return;
    }
    joins_ = true;
    participant_->join(name_.trimmed());
    update();
}

void FriendGame::resign()
{
    if (state() != Playing || isTakenOver())
        return;
    resigns_ = true;
    resignationSent_ = false;
    update();
}

// Only the host can end the game, so it is sent again after every interruption until he has.
void FriendGame::sendResignation()
{
    if (!isPlaying())
        resigns_ = false;
    if (!isConnected())
        resignationSent_ = false;
    else if (resigns_ && !std::exchange(resignationSent_, true))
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
    if (participant_ && (state() == Over || state() == Waiting))
        participant_->agreeToRematch();
}

void FriendGame::takeOver()
{
    if (!isTakenOver())
        return;
    const room::Access access = participant_->access();
    StoredSeat seat{access, isHost_, ownColor(), shownGame(), resigns_};
    createParticipant(access);
    restored_ = std::move(seat);
    update();
}

void FriendGame::leave()
{
    if (!isPlaying())
        emit left();
    problem_.clear();
    textProblem_.clear();
    if (isPlaying()) {
        // The way back is gone afterwards, so the seat elsewhere has to be played or taken over.
        if (isTakenOver())
            return;
        endText_ = isHost_ && !participant_
            ? tr("Der Raum war in dieser App und wurde mit ihr geschlossen. Deshalb hat die Partie kein Ergebnis.")
            : counts() ? tr("Du hast die Partie verlassen. Für %1 zählt sie als aufgegeben.").arg(friendName())
                       : tr("Du hast die Partie verlassen, bevor beide gezogen haben. Sie zählt nicht.");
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
    forgetGame();
    shownNumber_ = 0;
    fullSince_.reset();
    session_->endLive();
    updateTimes();
    updateSteps();
    clock_.stop();
    emit changed();
}

void FriendGame::openInAnalysis()
{
    if (state() != Over)
        return;
    if (!hasMoves()) {
        session_->endLive();
    } else if (session_->isLive() || !isSameGame(session_->game(), shownGame())) {
        if (!session_->isLive()) { // The user has loaded another one in the meantime.
            const GameFile file = file_;
            session_->beginLive([](const core::Move &) { });
            session_->showLive(shownGame(), std::nullopt);
            if (!file.url.isEmpty())
                session_->markSavedTo(file);
        }
        session_->intend(GameSession::Analyze);
    }
    emit openedInAnalysis();
}

void FriendGame::noteFile()
{
    if (session_->file().url.isEmpty() || session_->isModified())
        return;
    if (session_->isLive() || (state() == Over && isSameGame(session_->game(), shownGame())))
        file_ = session_->file();
}

void FriendGame::dismissProblem()
{
    problem_.clear();
    emit changed();
}

// After everything that happens in the room. The lock comes first when a game begins, and last when it ends.
void FriendGame::update()
{
    prepareGame();
    if (participant_ && participant_->isPlaying()) {
        lock_->setPlaying(true);
        if (game())
            restored_.reset();
        StoredSeat seat{participant_->access(), isHost_, ownColor(), shownGame(), resigns_};
        if (!saved_ || saved_->access.token != seat.access.token || saved_->resigns != resigns_ || !isSameGame(saved_->game, seat.game)) {
            if (lock_->storeSeat(seat))
                saved_ = std::move(seat);
            else if (!saved_ && !restored_ && game() && room::movesPlayed(game()->game()) == 0)
                // Not while the participant tells about it. Later in a game, its end would be worse.
                QMetaObject::invokeMethod(this, &FriendGame::giveUpUnstoredGame, Qt::QueuedConnection);
        }
    }
    if (const std::optional<room::PlayerState> state = friendState())
        friendName_ = state->name;
    else if (friendName_.isEmpty() && (game() || restored_))
        friendName_ = nameOf(shownGame(), room::otherColor(ownColor()));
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

    sendResignation();
    followDrawOffer();
    followPresentation();
    showGame();
    if (participant_ && !participant_->isPlaying())
        handleEnd();
    updateTimes();
    updateSteps();
    emit changed();
}

QString FriendGame::seatProblem() const
{
    return tr("Die App kann gerade nichts speichern. Nach einem Absturz mitten in der Partie wäre sie deshalb nicht mehr gesperrt. Schaffe freien Speicher und prüfe die Rechte von „%1“.")
        .arg(lock_->folder());
}

void FriendGame::giveUpUnstoredGame()
{
    if (saved_ || !isPlaying() || !game() || room::movesPlayed(game()->game()) > 0)
        return;
    leave();
    endText_ = seatProblem();
    emit changed();
}

// Nobody plays any more in this window: the game is over, or the player is not in the room.
void FriendGame::handleEnd()
{
    if (restored_) {
        restored_->game.markAbandoned();
        showGame();
    }
    // As long as the seat is stored, the app comes back here after a crash, so nothing gets lost.
    if (isPlaying()) {
        if (session_->isModified())
            file_ = {}; // The user has saved only a part of the game.
        keepGame();
    }
    saved_.reset();
    resigns_ = false;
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
        const QString text = roomProblemText(*problem, isUnfinished, isPresentationRoom());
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

void FriendGame::keepGame()
{
    keptAs_.clear();
    keepProblem_.clear();
    if (!hasMoves() || !archive_->isEnabled())
        return;
    const std::optional<GameFile> file = archive_->add(shownGame());
    if (!file) {
        keepProblem_ = tr("Die Partie ließ sich nicht automatisch sichern. Speichere sie selbst, und prüfe die Rechte und den freien Speicher von „%1“.")
                           .arg(archive_->folder());
        return;
    }
    keptAs_ = file->url.fileName();
    // A file that the user has chosen during the game still lacks its end, so that one stays unsaved.
    if (session_->file().url.isEmpty())
        session_->markSavedTo(*file);
    file_ = *file;
    emit gameKept(file->url);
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

void FriendGame::prepareGame()
{
    if (!game() || game()->number() == shownNumber_)
        return;
    if (shownNumber_ == 0 && !date_.isEmpty())
        return; // It is the one from before a restart, and the stored seat knows when it began.
    if (!keepProblem_.isEmpty())
        session_->endLive(); // The user wanted to keep the last game, so it waits below this one.
    forgetGame();
    const QDateTime now = QDateTime::currentDateTime();
    date_ = now.toString(QStringLiteral("yyyy.MM.dd"));
    time_ = now.toString(QStringLiteral("HH:mm:ss"));
}

void FriendGame::forgetGame()
{
    endText_.clear();
    keptAs_.clear();
    keepProblem_.clear();
    date_.clear();
    time_.clear();
    file_ = {};
    resigns_ = false;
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
        session_->beginLive([this](const core::Move &move) { participant_->move(move); });
        emit gameBegun();
    }
    const bool canMove = isRunning && !isTakenOver() && !resigns_;
    session_->showLive(shownGame(), canMove ? std::optional(ownColor()) : std::nullopt);
}

core::Game FriendGame::shownGame() const
{
    if (!game())
        return restored_ ? restored_->game : core::Game();
    core::Game shown = game()->game();
    if (!date_.isEmpty())
        shown.setHeader("Date", date_.toStdString());
    if (!time_.isEmpty())
        shown.setHeader("Time", time_.toStdString());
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

void FriendGame::followPresentation()
{
    if (!participant_ || !isPresentationRoom())
        return;
    const room::PresentationState presentation = participant_->presentation().state();
    if (presentation.endedBy) {
        // Not while the participant tells about it
        QMetaObject::invokeMethod(this, [this] {
            if (participant_ && isPresentationRoom() && participant_->presentation().state().endedBy)
                leave();
        }, Qt::QueuedConnection);
        return;
    }
    // Like a loaded game that is in no file. Unsaved moves on the board are asked about first.
    if (!isHost_ && participant_->presentationGame() && !std::exchange(presentedGameShown_, true)) {
        session_->receiveGame(*participant_->presentationGame());
        waitsForPresentedGame_ = session_->isReplacementPending();
    }
    // After a long absence the room ends the presentation, and it begins again when the friend is back.
    if (isHost_ && !isFriendPresent())
        presentationAsked_ = false;
    if (isHost_ && isFriendPresent() && !presentation.active && !std::exchange(presentationAsked_, true))
        participant_->startPresentation();
}

void FriendGame::updateSteps()
{
    const bool returns = isPlaying() || state() == Over;
    const QList<RoomStep> steps = way_ ? way_->steps(returns) : QList<RoomStep>();
    if (steps == steps_)
        return;
    steps_ = steps;
    emit stepsChanged();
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
