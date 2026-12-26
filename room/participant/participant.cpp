// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/participant/participant.h"

#include "room/protocol/json_format.h"
#include "room/protocol/timing.h"
#include "room/presentation/presented_game.h"

#include <algorithm>
#include <utility>

namespace room {

namespace {

constexpr milliseconds kFirstRetry = 1s;
constexpr milliseconds kLongestRetry = 8s;
// Until then the host has surely noticed the absence and ended the game.
constexpr milliseconds kGiveUpAfter = kAbsenceLimit + kSilenceLimit;
// After the device was asleep, there is at least this much time left to ask the host how the game has ended. A phone
// first has to find its network again.
constexpr milliseconds kAfterSleep = 30s;

RoomProblem problemOf(Refusal refusal)
{
    switch (refusal) {
    case Refusal::WrongSecret: return RoomProblem::WrongSecret;
    case Refusal::TooManyAttempts: return RoomProblem::TooManyAttempts;
    case Refusal::RoomFull: return RoomProblem::RoomFull;
    case Refusal::InvalidName: return RoomProblem::InvalidName;
    case Refusal::SeatLost: return RoomProblem::SeatLost;
    case Refusal::Replaced: return RoomProblem::OpenedElsewhere;
    case Refusal::InvalidMessage: return RoomProblem::RefusedByHost;
    case Refusal::RoomClosed: return RoomProblem::RoomClosed;
    }
    return RoomProblem::RefusedByHost;
}

} // namespace

Participant::Participant(Dial dial, const Access &access, AppStatusReader app, TimeSource &time, QObject *parent)
    : QObject(parent), m_dial(std::move(dial)), m_access(access), m_time(time), m_heardAt(time.now()),
      m_hostSeenAt(time.now()), m_retryDelay(kFirstRetry), m_isResuming(!access.token.isEmpty()),
      m_witness(std::move(app))
{
    m_alarm = time.createAlarm([this] { checkTimes(); });
    connectToHost();
}

Participant::~Participant()
{
    dropConnection();
}

Participant::State Participant::state() const
{
    if (m_closed)
        return State::Closed;
    if (m_access.token.isEmpty())
        return m_phase >= Phase::Greeted ? State::Invited : State::Connecting;
    return m_phase == Phase::Seated && !m_isSilent ? State::Joined : State::Interrupted;
}

bool Participant::isPlaying() const
{
    return !m_access.token.isEmpty() && (m_isResuming || (m_game && !m_game->end()));
}

std::optional<milliseconds> Participant::opponentAway() const
{
    const std::optional<PlayerState> &opponent = m_players[1 - m_seat];
    if (!opponent || !opponent->away)
        return std::nullopt;
    return *opponent->away + (m_time.now() - m_playersAt);
}

std::optional<ClockTimes> Participant::clock() const
{
    return m_game ? m_game->clock(m_time.now()) : std::nullopt;
}

void Participant::join(const QString &name)
{
    if (!m_name.isEmpty() || m_closed)
        return;
    m_name = name;
    if (m_phase == Phase::Greeted)
        sendJoin();
}

bool Participant::move(const core::Move &move)
{
    if (m_closed || !isPlaying() || !m_game)
        return false;
    const std::optional<MakeMove> message = m_game->move(move, m_time.now());
    if (!message)
        return false;
    // Otherwise it is sent once the host has told how the game stands.
    if (m_phase == Phase::Seated && !m_sendsMoveAgain)
        send(*message);
    emit changed();
    return true;
}

void Participant::resign()
{
    sendIfJoined(Resign{});
}

void Participant::agreeToDraw()
{
    sendIfJoined(AgreeToDraw{});
}

void Participant::declineDraw()
{
    sendIfJoined(DeclineDraw{});
}

void Participant::claimDraw()
{
    sendIfJoined(ClaimDraw{});
}

void Participant::agreeToRematch()
{
    sendIfJoined(AgreeToRematch{});
}

void Participant::leave()
{
    if (m_closed)
        return;
    if (m_phase == Phase::Seated)
        send(Leave{});
    close(std::nullopt);
    emit changed();
}

void Participant::connectToHost()
{
    m_retryAt.reset();
    m_phase = Phase::Dialing;
    m_connection = m_dial();
    connect(m_connection.get(), &Connection::opened, this, [this] {
        m_phase = Phase::Opened;
        m_heardAt = m_sentAt = m_time.now();
        schedule();
    });
    connect(m_connection.get(), &Connection::received, this, &Participant::receive);
    connect(m_connection.get(), &Connection::lost, this, [this] {
        loseConnection();
        emit changed();
    });
    schedule();
}

void Participant::receive(const QByteArray &bytes)
{
    m_heardAt = m_hostSeenAt = m_time.now();
    const bool wasSilent = std::exchange(m_isSilent, false);
    const std::optional<HostMessage> message = readHostMessage(bytes);
    const std::optional<RoomProblem> problem = message
        ? std::visit([this](const auto &content) { return handle(content); }, *message)
        : RoomProblem::InvalidMessage;
    if (problem)
        close(problem);
    schedule();
    const bool isNews = !message || !std::holds_alternative<Alive>(*message);
    if (isNews || wasSilent)
        emit changed();
}

std::optional<RoomProblem> Participant::handle(const Greeting &greeting)
{
    if (greeting.version != kProtocolVersion)
        return greeting.version > kProtocolVersion ? RoomProblem::AppOutdated : RoomProblem::HostOutdated;
    // The player has agreed to the first greeting, so it cannot change later.
    if (m_phase != Phase::Opened || (m_greeting && greeting != *m_greeting))
        return RoomProblem::InvalidMessage;
    m_greeting = greeting;
    m_phase = Phase::Greeted;
    if (!m_name.isEmpty() || !m_access.token.isEmpty())
        sendJoin();
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const Joined &joined)
{
    const bool isReturn = !m_access.token.isEmpty();
    if (m_phase != Phase::Joining || (isReturn && m_access.token != joined.token)
        || (isReturn && !m_isResuming && m_seat != joined.seat))
        return RoomProblem::InvalidMessage;
    m_access.token = joined.token;
    m_seat = joined.seat;
    m_presentation.setSeat(m_seat);
    m_presentation.dropRequest();
    m_phase = Phase::Seated;
    m_retryDelay = kFirstRetry;
    m_sendsMoveAgain = true;
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const RoomState &state)
{
    // Nobody plays in a room for a presentation. A game would lock the app.
    if (m_phase != Phase::Seated || !state.players[m_seat] || (m_game && !state.game) || (isPresentationRoom() && state.game))
        return RoomProblem::InvalidMessage;
    m_players = state.players;
    m_playersAt = m_time.now();
    if (state.game && !follow(*state.game))
        return RoomProblem::ImpossibleGame;
    m_isResuming = false;
    if (std::exchange(m_sendsMoveAgain, false) && m_game && m_game->unconfirmedMove())
        send(*m_game->unconfirmedMove());
    return std::nullopt;
}

bool Participant::follow(const GameState &state)
{
    const core::Color color = state.white == m_seat ? core::Color::White : core::Color::Black;
    if (!m_game || state.number != m_game->number()) {
        const bool isPossible = !m_game
            || (m_game->end() && state.number == m_game->number() + 1 && color != m_game->ownColor());
        if (!isPossible)
            return false;
        m_game.emplace(state.number, color, state.names, m_greeting->timeControl, m_isResuming);
        m_report.reset();
        m_witness.beginGame();
        // The host ends a presentation when the next game begins, but only it says so.
        m_presentation.forget();
    }
    return color == m_game->ownColor() && m_game->follow(state, m_time.now());
}

std::optional<RoomProblem> Participant::handle(const MoveRejected &rejected)
{
    if (!m_game)
        return RoomProblem::InvalidMessage;
    m_game->takeBack(rejected.number);
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const CheckQuestion &question)
{
    // The checks never end a game, so a question that makes no sense just stays without an answer.
    if (m_phase == Phase::Seated && m_game && m_greeting->fairPlayChecks && !question.nonce.isEmpty())
        send(m_witness.answer(question, m_game->confirmedGame(), clock()));
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const FairPlayReport &report)
{
    if (m_phase != Phase::Seated || !m_game || !m_game->end() || !m_greeting->fairPlayChecks)
        return RoomProblem::InvalidMessage;
    m_report = report;
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const Refused &refused)
{
    return problemOf(refused.reason);
}

const core::Game *Participant::presentationGame() const
{
    if (isPresentationRoom())
        return m_presentedGame ? &*m_presentedGame : nullptr;
    return m_game && m_game->end() && !isPlaying() ? &m_game->game() : nullptr;
}

bool Participant::isStrangerToTheGame() const
{
    return !isPresentationRoom() && std::ranges::any_of(m_players, [](const std::optional<PlayerState> &player) {
        return player && !player->hasPlayed;
    });
}

bool Participant::mayPresent() const
{
    return state() == State::Joined && presentationGame() && !m_presentation.isActive() && !isStrangerToTheGame();
}

void Participant::startPresentation()
{
    if (mayPresent())
        send(StartPresentation{});
}

void Participant::takeControl()
{
    if (state() != State::Joined)
        return;
    if (const std::optional<int> epoch = m_presentation.takeControl()) {
        send(TakeControl{*epoch});
        emit changed();
    }
}

void Participant::handOver()
{
    if (state() != State::Joined)
        return;
    if (const std::optional<int> epoch = m_presentation.handOver()) {
        send(HandOver{*epoch});
        emit changed();
    }
}

void Participant::endPresentation()
{
    if (m_presentation.isActive())
        sendIfJoined(EndPresentation{});
}

void Participant::lookAround()
{
    m_presentation.lookAround();
    emit changed();
}

void Participant::followAgain()
{
    m_presentation.followAgain();
    emit changed();
}

void Participant::present(const SharedView &view)
{
    if (m_presentation.role() == FollowedPresentation::Role::Leading && presentationGame() && fits(*presentationGame(), view))
        sendIfJoined(ShowView{view});
}

void Participant::share(const std::vector<SharedEvaluation> &evaluations)
{
    if (state() != State::Joined || !m_presentation.isActive())
        return;
    for (std::size_t first = 0; first < evaluations.size(); first += kMostEvaluationsPerMessage) {
        const auto begin = evaluations.begin() + static_cast<std::ptrdiff_t>(first);
        const auto end = evaluations.begin() + static_cast<std::ptrdiff_t>(std::min(evaluations.size(), first + kMostEvaluationsPerMessage));
        send(ShareEvaluations{{begin, end}});
    }
}

void Participant::setPaused(bool paused)
{
    if (m_presentation.isActive())
        sendIfJoined(SetPaused{paused});
}

std::optional<RoomProblem> Participant::handle(const PresentationState &state)
{
    // Never during a game, and never for a game that nobody knows here
    if (m_phase != Phase::Seated || (state.active && (isPlaying() || !presentationGame())))
        return RoomProblem::InvalidMessage;
    m_presentation.follow(state);
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const PresentedGame &game)
{
    if (m_phase != Phase::Seated || !isPresentationRoom() || (m_presentedGame && game.pgn != m_presentedPgn))
        return RoomProblem::InvalidMessage;
    std::optional<core::Game> presented = readPresentedGame(game.pgn);
    if (!presented || presentationInfo(*presented) != *m_greeting->presentation)
        return RoomProblem::ImpossibleGame;
    m_presentedGame = std::move(presented);
    m_presentedPgn = game.pgn;
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const ShowView &show)
{
    // Never during a game, and so never for one
    if (isPlaying())
        return RoomProblem::InvalidMessage;
    if (!m_presentation.isActive())
        return std::nullopt; // It was on its way when the presentation ended.
    const core::Game *game = presentationGame();
    if (!game || m_presentation.isLeaderConfirmed() || !fits(*game, show.view))
        return RoomProblem::InvalidMessage;
    m_presentation.show(show.view);
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const ShareEvaluations &share)
{
    if (isPlaying())
        return RoomProblem::InvalidMessage;
    if (!m_presentation.isActive())
        return std::nullopt;
    const PresentationState &state = m_presentation.state();
    const core::Game *game = presentationGame();
    const bool fit = game && !share.evaluations.empty() && std::ranges::all_of(share.evaluations, [&](const SharedEvaluation &evaluation) {
        const int from = evaluation.forGame ? state.source : state.leader;
        return from != m_seat && fits(*game, evaluation);
    });
    if (!fit)
        return RoomProblem::InvalidMessage;
    emit evaluationsReceived(share.evaluations);
    return std::nullopt;
}

std::optional<RoomProblem> Participant::handle(const SetPaused &paused)
{
    m_presentation.setOtherPaused(paused.paused);
    return std::nullopt;
}

void Participant::loseConnection()
{
    dropConnection();
    if (m_access.token.isEmpty()) {
        close(RoomProblem::NotConnected);
        return;
    }
    const bool hasSlept = noticeSleep();
    const milliseconds now = m_time.now();
    if (now >= m_hostSeenAt + kGiveUpAfter) {
        close(RoomProblem::HostUnreachable);
        return;
    }
    // The pause between two attempts is for a host that cannot be reached. After sleep, only this device was away.
    if (hasSlept)
        m_retryDelay = kFirstRetry;
    m_retryAt = hasSlept ? now : now + m_retryDelay;
    m_retryDelay = std::min(m_retryDelay * 2, kLongestRetry);
    schedule();
}

void Participant::dropConnection()
{
    if (!m_connection)
        return;
    discard(std::move(m_connection));
    m_phase = Phase::Dialing;
    m_isSilent = false;
}

void Participant::close(const std::optional<RoomProblem> &problem)
{
    dropConnection();
    m_retryAt.reset();
    // With this problem, the game goes on in another app with the same token, so the lock has to stay.
    if (problem != RoomProblem::OpenedElsewhere)
        m_access.token.clear();
    m_closed = true;
    m_problem = problem;
    m_presentation.forget();
}

void Participant::checkTimes()
{
    if (m_closed)
        return;
    noticeSleep();
    const milliseconds now = m_time.now();
    if (m_retryAt || m_phase == Phase::Dialing) {
        // The connection itself knows how long an attempt takes. Only a game cannot wait for it forever.
        if (!m_access.token.isEmpty() && now >= m_hostSeenAt + kGiveUpAfter) {
            close(RoomProblem::HostUnreachable);
            emit changed();
            return;
        }
        if (m_retryAt && now >= *m_retryAt)
            connectToHost();
        schedule();
        return;
    }
    const milliseconds silence = now - m_heardAt;
    if (silence >= (m_phase == Phase::Seated ? kDeadLimit : kSilenceLimit)) {
        loseConnection();
        emit changed();
        return;
    }
    if (now - m_sentAt >= kAliveInterval)
        send(Alive{});
    const bool wasSilent = std::exchange(m_isSilent, m_phase == Phase::Seated && silence >= kSilenceLimit);
    schedule();
    if (m_isSilent != wasSilent)
        emit changed();
}

bool Participant::noticeSleep()
{
    const milliseconds now = m_time.now();
    if (!m_alarmAt || now <= *m_alarmAt + kLateAlarm)
        return false;
    m_hostSeenAt = std::max(m_hostSeenAt, now - kGiveUpAfter + kAfterSleep);
    return true;
}

void Participant::schedule()
{
    m_alarmAt.reset();
    if (m_closed)
        return;
    if (m_retryAt) {
        // Not later than the end of all attempts, otherwise that would look as if the app had been asleep.
        m_alarmAt = std::min(*m_retryAt, m_hostSeenAt + kGiveUpAfter);
    } else if (m_phase != Phase::Dialing) {
        const milliseconds limit = m_phase == Phase::Seated && m_isSilent ? kDeadLimit : kSilenceLimit;
        m_alarmAt = std::min(m_heardAt + limit, m_sentAt + kAliveInterval);
    } else if (!m_access.token.isEmpty()) {
        m_alarmAt = m_hostSeenAt + kGiveUpAfter;
    }
    if (m_alarmAt)
        m_alarm->setAt(*m_alarmAt);
}

void Participant::send(const PlayerMessage &message)
{
    m_connection->send(writePlayerMessage(message));
    m_sentAt = m_time.now();
}

void Participant::sendIfJoined(const PlayerMessage &message)
{
    if (state() == State::Joined)
        send(message);
}

void Participant::sendJoin()
{
    send(Join{m_access.secret, m_name, m_access.token});
    m_phase = Phase::Joining;
}

} // namespace room
