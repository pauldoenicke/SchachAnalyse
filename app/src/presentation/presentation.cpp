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

// What waits for its position to come on the board. More would have to come from a changed app.
constexpr std::size_t kMostWaiting = 4096;
// Moves that the views of the leader may add to the game. Far more than a presentation needs, and no view is ever
// taken away again, because the moves of the follower may lead through it.
constexpr int kMostSharedMoves = 4500;

} // namespace

Presentation::Presentation(FriendGame *friendGame, GameSession *session, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), friendGame_(friendGame), session_(session), analysis_(analysis)
{
    connect(friendGame_, &FriendGame::changed, this, &Presentation::update);
    // Whoever leaves knows why it is over.
    connect(friendGame_, &FriendGame::left, this, [this] {
        if (role_ != None)
            endedHere_ = true;
    });
    connect(session_, &GameSession::gameChanged, this, &Presentation::update);
    connect(session_, &GameSession::liveChanged, this, &Presentation::update);
    connect(session_, &GameSession::replacementPendingChanged, this, &Presentation::update);
    connect(session_, &GameSession::asksChanged, this, &Presentation::update);
    connect(session_, &GameSession::settled, this, &Presentation::update);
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
    return participant && participant->mayPresent() && !participant->isPresentationRoom()
        && friendGame_->state() == FriendGame::Over && friendGame_->isFriendPresent() && friendGame_->counts()
        && !analysis_->isLocked();
}

QString Presentation::notTogether() const
{
    const room::Participant *participant = this->participant();
    if (!participant || !participant->presentationGame() || !participant->isStrangerToTheGame()
        || friendGame_->state() != FriendGame::Over || !friendGame_->isFriendPresent())
        return {};
    return tr("Gemeinsam analysieren geht nur, wenn ihr beide die Partie in diesem Raum gespielt habt. Mit „Präsentieren …“ in einem neuen Raum geht es trotzdem.");
}

QString Presentation::status() const
{
    const QString name = friendGame_->friendName();
    if (role_ != None && !isConnected())
        return tr("Die Verbindung zu %1 ist unterbrochen. Du kannst dich frei umsehen, bis sie wieder steht.").arg(name);
    if (role_ != None && !friendGame_->isFriendPresent())
        return tr("%1 ist gerade nicht erreichbar. Du kannst dich frei umsehen, bis %1 zurück ist.").arg(name);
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
    const bool settles = session_->isSwitching() || session_->isAsking() || session_->isReplacementPending()
        || session_->isSettling();
    if (role != None && (hadGame_ || awaitsGame_) && !onBoard && !settles && !ending_)
        stop(hadGame_ ? QString() : tr("Die Partie ist nicht auf dein Brett gekommen, deshalb ist die Präsentation zu Ende."));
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

    if (onBoard && !settles && !std::exchange(hadGame_, true)) {
        awaitsGame_ = false;
        // Only now, because questions about other games may have come first
        if (participant->presentation().isSource())
            analysis_->start();
    }
    // Both apps are in the room, so the board can follow.
    const bool joined = isConnected() && friendGame_->isFriendPresent();
    const bool steers = onBoard && joined && role == Following;
    const bool steered = std::exchange(steers_, steers);
    if (onBoard) {
        analysis_->setShared(!participant->presentation().isSource(), steers);
        takeWaiting();
    }
    session_->setSteered(steers);
    const bool viewChanged = participant->presentation().leaderView() != shownView_;
    if (steers && (!steered || viewChanged))
        queueLeaderView();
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
        // Also false: the other one may have missed the end of a pause.
        participant->setPaused(inBackground_);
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
    return shown.node(core::Game::kStart).position.fen() == presented->node(core::Game::kStart).position.fen()
        && std::ranges::equal(shown.mainLine(), presented->mainLine(), [&](core::Game::NodeId a, core::Game::NodeId b) {
               return shown.node(a).move == presented->node(b).move;
           });
}

void Presentation::begin()
{
    note_.clear();
    ownNote_.clear();
    endedHere_ = false;
    hadGame_ = false;
    audience_ = -1;
    waiting_.clear();
    // The guest of a room for a presentation gets the game from FriendGame, everybody else has it.
    awaitsGame_ = !friendGame_->isPresentationRoom() || friendGame_->isHost();
    // After a game against a friend, it becomes one like any other. Unsaved games may be asked about first, and so
    // about another game that the host has loaded while waiting.
    if (!friendGame_->isPresentationRoom() && friendGame_->state() == FriendGame::Over)
        friendGame_->openInAnalysis();
    else if (awaitsGame_ && !isGameOnBoard() && participant()->presentationGame())
        session_->setGame(*participant()->presentationGame());
    emit begun();
}

void Presentation::finish(bool endedByOther)
{
    const QString name = friendGame_->friendName();
    if (friendGame_->isPlaying())
        note_.clear(); // A new game has begun, nothing is lost.
    else if (endedHere_)
        note_ = ownNote_;
    else if (endedByOther && !friendGame_->isFriendPresent())
        note_ = tr("%1 hat den Raum verlassen, deshalb ist die Präsentation zu Ende. Deine Analyse bleibt.").arg(name);
    else if (endedByOther)
        note_ = tr("%1 hat die Präsentation beendet. Deine Analyse bleibt.").arg(name);
    else
        note_ = tr("Die Verbindung zu %1 ist abgebrochen, deshalb ist die Präsentation zu Ende. Deine Analyse bleibt.").arg(name);
    endedHere_ = false;
    hadGame_ = false;
    awaitsGame_ = false;
    steers_ = false;
    ownNote_.clear();
    audience_ = -1;
    sentView_.reset();
    shownView_.reset();
    queued_.clear();
    waiting_.clear();
    session_->setSteered(false);
    analysis_->setShared(false, false);
}

void Presentation::stop(const QString &note)
{
    ownNote_ = note;
    endedHere_ = true;
    ending_ = true;
    if (participant())
        participant()->endPresentation();
}

void Presentation::queueLeaderView()
{
    if (std::exchange(showsLater_, true))
        return;
    QMetaObject::invokeMethod(this, [this] {
        showsLater_ = false;
        if (steers_)
            showLeaderView();
    }, Qt::QueuedConnection);
}

void Presentation::showLeaderView()
{
    const std::optional<room::SharedView> view = participant() ? participant()->presentation().leaderView() : std::nullopt;
    if (!view)
        return;
    shownView_ = view;
    // The moves stay in the game, also for the next presentation of it.
    if (const core::Game::Node *start = &session_->game().node(core::Game::kStart); start != countedStart_) {
        countedStart_ = start;
        sharedMoves_ = 0;
    }
    sharedMoves_ += newMovesOf(session_->game(), *view);
    if (sharedMoves_ > kMostSharedMoves) {
        stop(tr("Von %1 kamen mehr ausprobierte Züge, als eine Präsentation braucht. Deshalb ist sie zu Ende. Deine Analyse bleibt.")
                 .arg(friendGame_->friendName()));
        update();
        return;
    }
    session_->showShared(pathOf(session_->game(), *view), shapesOf(view->squares), shapesOf(view->arrows));
    // Lines for moves that were not on the board yet
    takeWaiting();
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
        const auto same = std::ranges::find_if(waiting_, [&](const room::SharedEvaluation &waiting) {
            return waiting.forGame == evaluation.forGame && waiting.ply == evaluation.ply && waiting.line == evaluation.line;
        });
        if (same != waiting_.end())
            *same = evaluation;
        else if (waiting_.size() < kMostWaiting)
            waiting_.push_back(evaluation);
    }
    if (role_ != None && isGameOnBoard())
        takeWaiting();
}

// Results of the game count at once. Those of the board wait while it does not follow the leader, and until the
// leader has shown their position.
void Presentation::takeWaiting()
{
    std::vector<room::SharedEvaluation> later;
    for (room::SharedEvaluation &evaluation : std::exchange(waiting_, {})) {
        // Not even looked for while they wait, because the lines may be long and many
        if (!evaluation.forGame && !steers_) {
            later.push_back(std::move(evaluation));
            continue;
        }
        const std::optional<core::Game::NodeId> node = nodeAt(session_->game(), evaluation.ply, evaluation.line);
        if (node && (evaluation.forGame || steers_))
            analysis_->takeShared(*node, analysisOf(evaluation), evaluation.forGame);
        else if (!evaluation.forGame)
            later.push_back(std::move(evaluation));
    }
    waiting_ = std::move(later);
}
