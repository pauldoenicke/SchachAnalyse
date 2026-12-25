// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/host/room_host.h"

#include "core/notation/uci.h"
#include "room/access/nickname.h"
#include "room/access/secret.h"
#include "room/protocol/json_format.h"
#include "room/protocol/timing.h"
#include "room/presentation/presented_game.h"

#include <QRandomGenerator>

#include <algorithm>
#include <utility>

namespace room {

namespace {

constexpr int kMostWrongSecrets = 10;
// Connections that have not joined yet. The oldest one has to go if there are more.
constexpr int kMostStrangers = 8;

} // namespace

RoomHost::RoomHost(const RoomTerms &terms, const QByteArray &secret, TimeSource &time, QObject *parent)
    : QObject(parent), m_terms(terms), m_secret(secret), m_time(time), m_realNow(time.now()), m_slept(time.now())
{
    if (!terms.presentedGame.isEmpty()) {
        m_presented = readPresentedGame(terms.presentedGame);
        // Never a room for games instead
        m_isBroken = !m_presented;
        m_terms.fairPlayChecks = false;
        m_terms.timeControl.reset();
    }
    m_alarm = time.createAlarm([this] {
        readTime();
        checkTimes();
        sendNews();
    });
}

RoomHost::~RoomHost()
{
    for (const std::unique_ptr<Link> &link : m_links) {
        if (!link->refused)
            link->connection->send(writeHostMessage(Refused{Refusal::RoomClosed}));
        discard(std::move(link->connection));
    }
}

void RoomHost::add(std::unique_ptr<Connection> connection)
{
    readTime();
    checkTimes();
    const auto isStranger = [](const std::unique_ptr<Link> &link) { return !link->seat; };
    if (std::count_if(m_links.begin(), m_links.end(), isStranger) >= kMostStrangers)
        drop(std::find_if(m_links.begin(), m_links.end(), isStranger)->get());

    m_links.push_back(std::make_unique<Link>(Link{++m_linkCount, std::move(connection), m_now, m_now}));
    Link *link = m_links.back().get();
    connect(link->connection.get(), &Connection::received, this,
            [this, link](const QByteArray &bytes) { receive(link, bytes); });
    connect(link->connection.get(), &Connection::lost, this, [this, link] {
        readTime();
        drop(link); // first, because checkTimes() may drop it as well
        checkTimes();
        sendNews();
    });
    if (m_isBroken) {
        refuse(link, Refusal::RoomClosed);
        return;
    }
    send(link, Greeting{kProtocolVersion, m_terms.timeControl, m_terms.fairPlayChecks,
                        m_presented ? std::optional(presentationInfo(*m_presented)) : std::nullopt});
    sendNews();
}

// While the host sleeps, nobody can move, so that time does not count. Only the systems differ in whether their time
// goes on during sleep.
void RoomHost::readTime()
{
    const milliseconds now = m_time.now();
    const milliseconds pause = now - m_realNow;
    const bool slept = m_alarmAt && now - m_slept > *m_alarmAt + kLateAlarm;
    if (slept)
        m_slept += pause;
    m_realNow = now;
    m_now = now - m_slept;
    if (!slept)
        return;
    for (std::optional<Seat> &seat : m_seats) {
        if (seat)
            seat->hostSlept = true;
    }
    if (m_referee)
        m_referee->addSleep(pause);
    // Whoever heard nothing for this long has given up the connection. Nothing else tells that to a device that has
    // slept, and waiting for its silence would take as long again. A message proves the opposite, see receive().
    if (pause >= kDeadLimit) {
        for (const std::unique_ptr<Link> &link : m_links)
            link->heardAt = m_now - kDeadLimit;
    }
    // By now the other player has given up, and it was not their fault.
    if (isPlaying() && pause >= kAbsenceLimit)
        m_game->abandon(std::nullopt, m_now);
    stateChanged(); // The participants have let their clocks run on.
}

void RoomHost::receive(Link *link, const QByteArray &bytes)
{
    if (link->refused)
        return;
    readTime();
    link->heardAt = m_now;
    checkTimes();
    if (link->seat) {
        Seat &seat = *m_seats[*link->seat];
        seat.hostSlept = false;
        if (seat.awaySince) {
            seat.awaySince.reset();
            stateChanged();
        }
    }

    const std::optional<PlayerMessage> message = readPlayerMessage(bytes);
    const bool joins = message && std::holds_alternative<Join>(*message);
    const bool isAlive = message && std::holds_alternative<Alive>(*message);
    if (!message || (!isAlive && joins == link->seat.has_value()))
        refuse(link, Refusal::InvalidMessage);
    else
        std::visit([&](const auto &content) { handle(link, content); }, *message);
    sendNews();
}

void RoomHost::drop(Link *link)
{
    standUp(link);
    discard(std::move(link->connection));
    std::erase_if(m_links, [link](const std::unique_ptr<Link> &other) { return other.get() == link; });
}

void RoomHost::handle(Link *link, const Join &join)
{
    const std::variant<int, Refusal> seat = seatFor(join);
    const int *number = std::get_if<int>(&seat);
    if (!number)
        refuse(link, std::get<Refusal>(seat));
    else if (link->number < m_seats[*number]->newestLink)
        refuse(link, Refusal::Replaced); // It took longer than the next connection of the same player.
    else
        sitDown(link, *number);
}

std::variant<int, Refusal> RoomHost::seatFor(const Join &join)
{
    if (!join.token.isEmpty()) {
        for (int seat = 0; seat < 2; ++seat) {
            if (m_seats[seat] && isSameSecret(m_seats[seat]->token, join.token))
                return seat;
        }
        return Refusal::SeatLost;
    }

    if (m_wrongSecrets >= kMostWrongSecrets)
        return Refusal::TooManyAttempts;
    if (!isSameSecret(m_secret, join.secret)) {
        ++m_wrongSecrets;
        return Refusal::WrongSecret;
    }
    if (!isNickname(join.name))
        return Refusal::InvalidName;
    std::optional<int> free;
    for (int seat = 1; seat >= 0; --seat) {
        const bool isEmpty = !m_seats[seat];
        if (isEmpty || (!free && !isPlaying() && m_seats[seat]->awaySince))
            free = seat;
    }
    if (!free)
        return Refusal::RoomFull;
    m_seats[*free] = Seat{join.name, createSecret(), m_seats[*free] ? m_seats[*free]->link : nullptr};
    return *free;
}

void RoomHost::sitDown(Link *link, int number)
{
    Seat &seat = *m_seats[number];
    if (Link *old = seat.link) {
        old->seat.reset();
        refuse(old, Refusal::Replaced);
        if (m_referee)
            m_referee->forgetQuestions(colorOf(number), m_now);
    }
    link->seat = number;
    seat.link = link;
    seat.newestLink = link->number;
    seat.awaySince.reset();
    seat.hostSlept = false;
    seat.movesSent = 0;
    seat.reportSent = false;
    send(link, Joined{seat.token, number});
    if (m_presented)
        send(link, PresentedGame{*writePresentedGame(*m_presented)});
    // Somebody new in a room for games has not played the last game, which is none of their business.
    if (!m_presented && !seat.hasPlayed && m_presentation.stop())
        presentationChanged();
    // Only rooms that have known a presentation talk about it.
    seat.presentationIsOld = m_presented || m_presentation.state() != PresentationState{};
    // Whoever leads or shares the analysis has to tell everything again.
    if (m_presentation.welcome())
        presentationChanged();
    stateChanged();
}

void RoomHost::refuse(Link *link, Refusal reason)
{
    send(link, Refused{reason});
    // The connection stays open for a moment, because closing it could overtake the message.
    link->refused = true;
    standUp(link);
}

// The seat stays reserved.
void RoomHost::standUp(Link *link)
{
    if (!link->seat)
        return;
    const int seat = *link->seat;
    link->seat.reset();
    m_seats[seat]->link = nullptr;
    m_seats[seat]->wantsRematch = false;
    if (m_referee)
        m_referee->forgetQuestions(colorOf(seat), m_now);
    setAway(seat);
}

void RoomHost::handle(Link *link, const MakeMove &move)
{
    // Without a running game the message is late. The participant learns about the end anyway.
    if (!isPlaying())
        return;
    if (m_game->play(colorOf(*link->seat), move.number, move.uci, m_now))
        stateChanged();
    else
        send(link, MoveRejected{move.number});
}

void RoomHost::handle(Link *link, const CheckAnswer &answer)
{
    if (m_referee)
        m_referee->check(colorOf(*link->seat), answer, *m_game, m_now);
}

void RoomHost::handle(Link *link, const Resign &)
{
    if (!isPlaying())
        return;
    m_game->resign(colorOf(*link->seat), m_now);
    stateChanged();
}

void RoomHost::handle(Link *link, const AgreeToDraw &)
{
    if (!isPlaying())
        return;
    m_game->agreeToDraw(colorOf(*link->seat), m_now);
    stateChanged();
}

void RoomHost::handle(Link *link, const DeclineDraw &)
{
    if (!isPlaying())
        return;
    m_game->declineDraw(colorOf(*link->seat), m_now);
    stateChanged();
}

void RoomHost::handle(Link *link, const ClaimDraw &)
{
    if (!isPlaying())
        return;
    m_game->claimDraw(colorOf(*link->seat), m_now);
    stateChanged();
}

void RoomHost::handle(Link *link, const AgreeToRematch &)
{
    if (!m_game || isPlaying())
        return;
    m_seats[*link->seat]->wantsRematch = true;
    stateChanged();
}

void RoomHost::handle(Link *link, const Leave &)
{
    const int seat = *link->seat;
    if (isPlaying())
        m_game->resign(colorOf(seat), m_now);
    if (m_presentation.end(seat))
        presentationChanged();
    drop(link);
    m_seats[seat].reset();
    stateChanged();
}

const core::Game *RoomHost::presentedGame() const
{
    if (m_presented)
        return &*m_presented;
    return m_game && m_game->end() ? &m_game->game() : nullptr;
}

// Never during a game, and only with both players there, who have both played the last game.
bool RoomHost::mayPresent() const
{
    const bool bothThere = std::ranges::all_of(m_seats, [](const std::optional<Seat> &seat) {
        return seat && seat->link && !seat->awaySince;
    });
    if (!bothThere || !presentedGame())
        return false;
    return m_presented || std::ranges::all_of(m_seats, [](const std::optional<Seat> &seat) { return seat->hasPlayed; });
}

void RoomHost::presentationChanged(std::optional<int> onlyFor)
{
    for (int number = 0; number < 2; ++number) {
        if (m_seats[number] && (!onlyFor || *onlyFor == number))
            m_seats[number]->presentationIsOld = true;
    }
}

void RoomHost::relay(Link *from, const HostMessage &message)
{
    const std::optional<Seat> &other = m_seats[1 - *from->seat];
    if (other && other->link)
        send(other->link, message);
}

// Requests that do not count are answered with the state, so that the player sees the decision.
void RoomHost::handle(Link *link, const StartPresentation &)
{
    const bool changed = mayPresent() && m_presentation.start(*link->seat);
    presentationChanged(changed ? std::nullopt : link->seat);
}

void RoomHost::handle(Link *link, const TakeControl &take)
{
    const bool changed = m_presentation.takeControl(*link->seat, take.epoch);
    presentationChanged(changed ? std::nullopt : link->seat);
}

void RoomHost::handle(Link *link, const HandOver &handOver)
{
    const bool changed = m_presentation.handOver(*link->seat, handOver.epoch);
    presentationChanged(changed ? std::nullopt : link->seat);
}

void RoomHost::handle(Link *link, const EndPresentation &)
{
    const bool changed = m_presentation.end(*link->seat);
    presentationChanged(changed ? std::nullopt : link->seat);
}

// A view or evaluation from somebody who no longer leads was on its way while the leader changed. It is dropped.
void RoomHost::handle(Link *link, const ShowView &show)
{
    if (!isPlaying() && m_presentation.mayShow(*link->seat) && fits(*presentedGame(), show.view))
        relay(link, show);
}

void RoomHost::handle(Link *link, const ShareEvaluations &share)
{
    const bool mayShare = !isPlaying() && m_presentation.isActive() && !share.evaluations.empty()
        && std::ranges::all_of(share.evaluations, [&](const SharedEvaluation &evaluation) {
               return m_presentation.mayShare(*link->seat, evaluation.forGame) && fits(*presentedGame(), evaluation);
           });
    if (mayShare)
        relay(link, share);
}

void RoomHost::handle(Link *link, const SetPaused &paused)
{
    if (m_presentation.isActive())
        relay(link, paused);
}

void RoomHost::checkTimes()
{
    if (isPlaying()) {
        m_game->checkTime(m_now);
        if (m_game->end())
            stateChanged();
    }

    std::vector<Link *> dead;
    for (const std::unique_ptr<Link> &link : m_links) {
        const milliseconds silence = m_now - link->heardAt;
        if (silence >= (link->seat ? kDeadLimit : kSilenceLimit))
            dead.push_back(link.get());
        else if (link->seat && silence >= kSilenceLimit)
            setAway(*link->seat);
    }
    for (Link *link : dead)
        drop(link);

    // A presentation waits for an absent player as long as a game would.
    const bool isAbsent = std::ranges::any_of(m_seats, [this](const std::optional<Seat> &seat) {
        return seat && seat->awaySince && m_now - *seat->awaySince >= kAbsenceLimit;
    });
    if (isAbsent && m_presentation.stop())
        presentationChanged();

    if (!isPlaying())
        return;
    for (int seat = 0; seat < 2 && isPlaying(); ++seat) {
        if (!m_seats[seat]->awaySince || m_now - *m_seats[seat]->awaySince < kAbsenceLimit)
            continue;
        const bool isOwnFault = !m_seats[1 - seat]->awaySince && !m_seats[seat]->hostSlept;
        m_game->abandon(isOwnFault ? std::optional(colorOf(seat)) : std::nullopt, m_now);
        stateChanged();
    }
}

void RoomHost::setAway(int number)
{
    Seat &seat = *m_seats[number];
    if (seat.awaySince)
        return;
    seat.awaySince = m_now;
    if (m_referee)
        m_referee->excuse(colorOf(number), m_now);
    stateChanged();
}

void RoomHost::startGameIfReady()
{
    if (m_presented)
        return; // Nobody plays in this room.
    for (const std::optional<Seat> &seat : m_seats) {
        if (!seat || seat->awaySince || (m_game && !seat->wantsRematch))
            return;
    }
    if (isPlaying())
        return;
    if (m_game) {
        m_whiteSeat = 1 - m_whiteSeat;
    } else {
        const bool firstIsWhite = m_terms.firstColor == ColorChoice::Random
            ? QRandomGenerator::system()->bounded(2) == 0
            : m_terms.firstColor == ColorChoice::White;
        m_whiteSeat = firstIsWhite ? 0 : 1;
    }
    ++m_gameNumber;
    // The analysis of the last game must not stay open during the next one.
    if (m_presentation.stop())
        presentationChanged();
    m_names = {m_seats[m_whiteSeat]->name, m_seats[1 - m_whiteSeat]->name};
    m_game.emplace(m_terms.timeControl);
    m_report.reset();
    if (m_terms.fairPlayChecks)
        m_referee.emplace(m_now);
    for (std::optional<Seat> &seat : m_seats) {
        seat->wantsRematch = false;
        seat->hasPlayed = true;
        seat->movesSent = 0;
        seat->reportSent = false;
    }
    stateChanged();
}

// Everything that somebody has to know now. The last step after every event.
void RoomHost::sendNews()
{
    startGameIfReady();
    if (m_referee && !isPlaying()) {
        m_report = m_referee->finish(m_now);
        m_referee.reset();
    }
    for (int number = 0; number < 2; ++number) {
        if (!m_seats[number] || !m_seats[number]->link)
            continue;
        Seat &seat = *m_seats[number];
        const bool asks = m_referee && !seat.awaySince && m_now >= m_referee->nextQuestionAt(colorOf(number));
        if (seat.stateIsOld || asks)
            sendState(number);
        if (std::exchange(seat.presentationIsOld, false))
            send(seat.link, m_presentation.state());
        if (asks)
            send(seat.link, m_referee->ask(colorOf(number), *m_game, m_now));
        if (m_report && seat.hasPlayed && !seat.reportSent)
            send(seat.link, *m_report);
        seat.reportSent = m_report.has_value();
    }
    for (const std::unique_ptr<Link> &link : m_links) {
        if (!link->refused && m_now - link->sentAt >= kAliveInterval)
            send(link.get(), Alive{});
    }
    schedule();
}

void RoomHost::sendState(int receiver)
{
    RoomState state;
    for (int number = 0; number < 2; ++number) {
        if (const std::optional<Seat> &seat = m_seats[number]) {
            state.players[number] = PlayerState{seat->name, std::nullopt, seat->wantsRematch, seat->hasPlayed};
            if (seat->awaySince)
                state.players[number]->away = m_now - *seat->awaySince;
        }
    }
    Seat &seat = *m_seats[receiver];
    if (m_game && seat.hasPlayed) {
        const core::Game &game = m_game->game();
        GameState news{m_gameNumber, m_whiteSeat, seat.movesSent};
        for (std::size_t i = static_cast<std::size_t>(seat.movesSent) + 1; i < game.mainLine().size(); ++i) {
            const core::Game::Node &node = game.node(game.mainLine()[i]);
            news.moves.push_back(core::writeUci(*node.move));
            if (node.annotation.clock)
                news.left.push_back(*node.annotation.clock);
        }
        if (m_game->clock())
            news.clock = m_game->clock()->left(m_now);
        news.drawOffer = m_game->drawOffer();
        news.end = m_game->end();
        news.names = m_names;
        seat.movesSent = movesPlayed(game);
        state.game = std::move(news);
    }
    seat.stateIsOld = false;
    send(seat.link, state);
}

void RoomHost::send(Link *link, const HostMessage &message)
{
    link->connection->send(writeHostMessage(message));
    link->sentAt = m_now;
}

void RoomHost::schedule()
{
    std::optional<milliseconds> next;
    const auto consider = [&next](milliseconds time) { next = next ? std::min(*next, time) : time; };
    if (m_game && m_game->deadline())
        consider(*m_game->deadline());
    for (const std::unique_ptr<Link> &link : m_links) {
        if (link->refused || !link->seat)
            consider(link->heardAt + kSilenceLimit);
        if (!link->refused)
            consider(link->sentAt + kAliveInterval);
    }
    for (int number = 0; number < 2; ++number) {
        const std::optional<Seat> &seat = m_seats[number];
        if (!seat)
            continue;
        if (seat->link)
            consider(seat->link->heardAt + (seat->awaySince ? kDeadLimit : kSilenceLimit));
        if ((isPlaying() || m_presentation.isActive()) && seat->awaySince)
            consider(*seat->awaySince + kAbsenceLimit);
        if (m_referee && !seat->awaySince)
            consider(m_referee->nextQuestionAt(colorOf(number)));
    }
    m_alarmAt = next;
    if (next)
        m_alarm->setAt(*next + m_slept);
}

core::Color RoomHost::colorOf(int seat) const
{
    return seat == m_whiteSeat ? core::Color::White : core::Color::Black;
}

void RoomHost::stateChanged()
{
    for (std::optional<Seat> &seat : m_seats) {
        if (seat)
            seat->stateIsOld = true;
    }
}

} // namespace room
