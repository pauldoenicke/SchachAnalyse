// SPDX-License-Identifier: GPL-3.0-or-later
#include "presentation/presentation.h"

#include "analysis/game_analysis.h"
#include "friend/friend_game.h"
#include "game/game_session.h"
#include "presentation/shared_analysis.h"
#include "presentation/shared_board.h"
#include "room/participant/participant.h"

#include <QGuiApplication>

#include <algorithm>
#include <utility>

namespace {

// What waits for the game to come on the board. More would have to come from a changed app.
constexpr std::size_t kMostWaiting = 4096;

} // namespace

Presentation::Presentation(FriendGame *friendGame, GameSession *session, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), friendGame_(friendGame), session_(session), analysis_(analysis)
{
    connect(friendGame_, &FriendGame::changed, this, &Presentation::update);
    connect(session_, &GameSession::gameChanged, this, &Presentation::update);
    connect(session_, &GameSession::liveChanged, this, &Presentation::update);
    connect(session_, &GameSession::replacementPendingChanged, this, &Presentation::update);
    connect(session_, &GameSession::asksChanged, this, &Presentation::update);
    connect(session_, &GameSession::positionChanged, this, &Presentation::sendView);
    connect(session_->drawing(), &BoardDrawing::changed, this, &Presentation::sendView);
    connect(analysis_, &GameAnalysis::resultFound, this, [this](core::Game::NodeId node, bool forGame) {
        queue(static_cast<int>(node), forGame);
    });
    if (qGuiApp) {
        connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            // A window without focus on the desktop is still on the screen.
            setInBackground(state == Qt::ApplicationSuspended || state == Qt::ApplicationHidden);
        });
    }
}

Presentation *Presentation::create(QQmlEngine *engine, QJSEngine *)
{
    return new Presentation(engine->singletonInstance<FriendGame *>("SchachAnalyse", "FriendGame"),
                            engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"),
                            engine->singletonInstance<GameAnalysis *>("SchachAnalyse", "GameAnalysis"));
}

room::Participant *Presentation::participant() const
{
    return friendGame_->participant();
}

bool Presentation::canStart() const
{
    const room::Participant *participant = this->participant();
    return participant && participant->state() == room::Participant::State::Joined && !participant->isPresentationRoom()
        && participant->presentationGame() && !participant->presentation().isActive() && friendGame_->state() == FriendGame::Over
        && friendGame_->isFriendPresent() && friendGame_->counts() && !analysis_->isLocked();
}

QString Presentation::status() const
{
    const QString name = friendGame_->friendName();
    if (role_ != None && !isConnected())
        return tr("Die Verbindung zu %1 ist unterbrochen. Du kannst dich frei umsehen, bis sie wieder steht.").arg(name);
    switch (role_) {
    case None: break;
    case Leading: return tr("Du präsentierst. %1 sieht dein Brett.").arg(name);
    case Following: return tr("%1 präsentiert. Dein Brett folgt automatisch.").arg(name);
    case LookingAround: return tr("Du siehst dich frei um. %1 präsentiert weiter.").arg(name);
    }
    return {};
}

QString Presentation::note() const
{
    if (role_ != None && isConnected() && participant()->presentation().isOtherPaused())
        return tr("%1 hat die App verlassen. Die Analyse wartet, bis %1 zurück ist.").arg(friendGame_->friendName());
    return note_;
}

bool Presentation::isConnected() const
{
    return participant() && participant()->state() == room::Participant::State::Joined;
}

void Presentation::start()
{
    if (canStart())
        participant()->startPresentation();
}

void Presentation::handOver()
{
    if (role_ == Leading && isConnected())
        participant()->handOver();
}

void Presentation::takeControl()
{
    if ((role_ == Following || role_ == LookingAround) && isConnected())
        participant()->takeControl();
}

void Presentation::lookAround()
{
    if (role_ == Following)
        participant()->lookAround();
}

void Presentation::followAgain()
{
    if (role_ == LookingAround)
        participant()->followAgain();
}

void Presentation::end()
{
    if (role_ == None)
        return;
    endedHere_ = true;
    if (!isConnected()) {
        // The room would not hear about it. Without a way back, the presentation ends with it.
        friendGame_->leave();
        return;
    }
    ending_ = true;
    participant()->endPresentation();
    update();
}

void Presentation::dismissNote()
{
    if (note_.isEmpty())
        return;
    note_.clear();
    emit changed();
}

void Presentation::setInBackground(bool inBackground)
{
    if (inBackground == inBackground_)
        return;
    inBackground_ = inBackground;
    if (role_ != None && isConnected())
        participant()->setPaused(inBackground);
}

// Whoever changes something may hear about it here, and calls back.
void Presentation::update()
{
    if (std::exchange(updating_, true)) {
        updatesAgain_ = true;
        return;
    }
    do {
        updatesAgain_ = false;
        refresh();
    } while (updatesAgain_);
    updating_ = false;
    emit changed();
}

void Presentation::refresh()
{
    // The room may already have dropped the participant that has told about the end.
    const bool endedByOther = watched_ && watched_->presentation().endedByOther();
    room::Participant *const participant = this->participant();
    if (participant != watched_)
        watch(participant);

    Role role = None;
    if (participant) {
        switch (participant->presentation().role()) {
        case room::FollowedPresentation::Role::None: break;
        case room::FollowedPresentation::Role::Leading: role = Leading; break;
        case room::FollowedPresentation::Role::Following: role = Following; break;
        case room::FollowedPresentation::Role::LookingAround: role = LookingAround; break;
        }
    }
    if (role == None)
        ending_ = false;
    const bool onBoard = role != None && isGameOnBoard();
    // Another game has taken the place of the presented one.
    const bool settles = session_->isSwitching() || session_->isAsking() || session_->isReplacementPending();
    if (role != None && hadGame_ && !onBoard && !settles && !ending_) {
        endedHere_ = true;
        ending_ = true;
        participant->endPresentation();
    }
    if (ending_)
        role = None;

    const Role before = std::exchange(role_, role);
    if (before == None && role != None)
        begin();
    if (before != None && role == None) {
        finish(endedByOther);
        return;
    }
    if (role == None)
        return;

    hadGame_ = hadGame_ || onBoard;
    const bool joined = isConnected();
    if (onBoard) {
        analysis_->setShared(!participant->presentation().isSource(), role == Following && joined);
        takeWaiting();
    }
    const bool steers = onBoard && joined && role == Following;
    session_->setSteered(steers);
    const bool viewChanged = participant->presentation().leaderView() != shownView_;
    if (steers && (!std::exchange(steers_, true) || viewChanged))
        showLeaderView();
    steers_ = steers;
    if (role != Leading)
        sentView_.reset();
    if (!onBoard || !joined)
        return;
    // The other app has (re)joined, or the presentation has begun: it needs everything.
    if (const int audience = participant->presentation().state().audience; audience != audience_) {
        audience_ = audience;
        sentView_.reset();
        if (participant->presentation().isSource())
            shareGame();
        if (inBackground_)
            participant->setPaused(true);
    }
    if (role == Leading)
        sendView();
}

void Presentation::watch(room::Participant *participant)
{
    if (watched_)
        watched_->disconnect(this);
    watched_ = participant;
    if (!participant)
        return;
    connect(participant, &room::Participant::changed, this, &Presentation::update);
    connect(participant, &room::Participant::evaluationsReceived, this, &Presentation::receive);
}

bool Presentation::isGameOnBoard() const
{
    const room::Participant *participant = this->participant();
    const core::Game *presented = participant ? participant->presentationGame() : nullptr;
    if (!presented || session_->isLive() || session_->isReplacementPending())
        return false;
    const core::Game &shown = session_->game();
    return std::ranges::equal(shown.mainLine(), presented->mainLine(), [&](core::Game::NodeId a, core::Game::NodeId b) {
        return shown.node(a).move == presented->node(b).move;
    });
}

void Presentation::begin()
{
    note_.clear();
    endedHere_ = false;
    hadGame_ = false;
    audience_ = -1;
    // After a game against a friend, it becomes one like any other. Unsaved games may be asked about first.
    if (friendGame_->state() == FriendGame::Over)
        friendGame_->openInAnalysis();
    if (participant()->presentation().isSource())
        analysis_->start();
    emit begun();
}

void Presentation::finish(bool endedByOther)
{
    const QString name = friendGame_->friendName();
    if (endedHere_)
        note_.clear();
    else if (endedByOther && !friendGame_->isFriendPresent())
        note_ = tr("%1 hat den Raum verlassen, deshalb ist die Präsentation zu Ende. Deine Analyse bleibt.").arg(name);
    else if (endedByOther)
        note_ = tr("%1 hat die Präsentation beendet. Deine Analyse bleibt.").arg(name);
    else
        note_ = tr("Die Verbindung zu %1 ist abgebrochen, deshalb ist die Präsentation zu Ende. Deine Analyse bleibt.").arg(name);
    endedHere_ = false;
    hadGame_ = false;
    steers_ = false;
    audience_ = -1;
    sentView_.reset();
    shownView_.reset();
    queued_.clear();
    waiting_.clear();
    session_->setSteered(false);
    analysis_->setShared(false, false);
}

void Presentation::showLeaderView()
{
    const std::optional<room::SharedView> &view = participant()->presentation().leaderView();
    if (!view)
        return;
    shownView_ = view;
    session_->showShared(pathOf(session_->game(), *view), shapesOf(view->squares), shapesOf(view->arrows));
}

void Presentation::sendView()
{
    if (role_ != Leading || !isConnected() || !isGameOnBoard())
        return;
    const std::optional<room::SharedView> view = sharedView(session_->game(), session_->currentNode(), *session_->drawing());
    if (!view || view == sentView_)
        return;
    const bool moved = !sentView_ || sentView_->ply != view->ply || sentView_->line != view->line;
    sentView_ = view;
    participant()->present(*view);
    // Lines that were found before
    if (moved && analysis_->details(session_->currentNode()))
        queue(session_->currentNode(), false);
}

void Presentation::shareGame()
{
    for (const core::Game::NodeId node : session_->game().mainLine()) {
        if (analysis_->gameResult(node))
            queue(static_cast<int>(node), true);
    }
}

void Presentation::queue(int node, bool forGame)
{
    if (role_ == None || std::ranges::find(queued_, std::pair(node, forGame)) != queued_.end())
        return;
    if (queued_.empty())
        QMetaObject::invokeMethod(this, &Presentation::sendQueued, Qt::QueuedConnection);
    queued_.emplace_back(node, forGame);
}

// Results come in bundles, for example from the cache. They are sent together.
void Presentation::sendQueued()
{
    const std::vector<std::pair<int, bool>> queued = std::exchange(queued_, {});
    if (role_ == None || !isConnected() || !isGameOnBoard())
        return;
    const bool isSource = participant()->presentation().isSource();
    std::vector<room::SharedEvaluation> evaluations;
    for (const auto &[node, forGame] : queued) {
        const auto id = static_cast<core::Game::NodeId>(node);
        // Only the leader's board counts, and only the source's game.
        const bool mayShare = forGame ? isSource : role_ == Leading && node == session_->currentNode();
        const std::optional<Analysis> analysis = !mayShare ? std::nullopt : forGame ? analysis_->gameResult(id) : analysis_->details(id);
        if (!analysis)
            continue;
        if (std::optional<room::SharedEvaluation> evaluation = sharedEvaluation(session_->game(), id, *analysis, forGame))
            evaluations.push_back(std::move(*evaluation));
    }
    if (!evaluations.empty())
        participant()->share(evaluations);
}

void Presentation::receive(const std::vector<room::SharedEvaluation> &evaluations)
{
    for (const room::SharedEvaluation &evaluation : evaluations) {
        if (waiting_.size() < kMostWaiting)
            waiting_.push_back(evaluation);
    }
    if (role_ != None && isGameOnBoard())
        takeWaiting();
}

void Presentation::takeWaiting()
{
    for (const room::SharedEvaluation &evaluation : std::exchange(waiting_, {})) {
        if (const std::optional<core::Game::NodeId> node = nodeAt(session_->game(), evaluation.ply, evaluation.line))
            analysis_->takeShared(*node, analysisOf(evaluation), evaluation.forGame);
    }
}
