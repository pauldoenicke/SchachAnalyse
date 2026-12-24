// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/participant/followed_game.h"

#include "core/notation/uci.h"
#include "room/rules/game_end.h"

namespace room {

namespace {

// As in PGN: seconds and increment, or - without a clock
std::string writeTimeControl(const std::optional<TimeControl> &control)
{
    if (!control)
        return "-";
    const auto seconds = [](milliseconds time) { return QString::number(time.count() / 1000.0).toStdString(); };
    if (control->increment == milliseconds(0))
        return seconds(control->initial);
    return seconds(control->initial) + '+' + seconds(control->increment);
}

} // namespace

FollowedGame::FollowedGame(int number, core::Color ownColor, const std::array<QString, 2> &names,
                           const std::optional<TimeControl> &control, bool isResumed)
    : m_number(number), m_ownColor(ownColor), m_isResumed(isResumed)
{
    m_confirmed.setHeader("White", names[0].toStdString());
    m_confirmed.setHeader("Black", names[1].toStdString());
    m_confirmed.setHeader("TimeControl", writeTimeControl(control));
    if (control)
        m_clock.emplace(ClockTimes{control->initial, control->initial});
}

std::optional<ClockTimes> FollowedGame::clock(milliseconds now) const
{
    if (!m_clock)
        return std::nullopt;
    return m_clock->left(m_unconfirmed ? m_movedAt : now);
}

std::optional<MakeMove> FollowedGame::move(const core::Move &move, milliseconds now)
{
    if (m_end || m_unconfirmed || lastPosition(m_confirmed).sideToMove() != m_ownColor)
        return std::nullopt;
    core::Game shown = m_confirmed;
    const std::optional<core::Game::NodeId> id = shown.play(move);
    if (!id)
        return std::nullopt;
    m_unconfirmed = MakeMove{movesPlayed(m_confirmed), core::writeUci(move)};
    m_movedAt = now;
    if (m_clock)
        shown.annotation(*id).clock = m_clock->left(m_ownColor, now);
    m_shown = std::move(shown);
    return m_unconfirmed;
}

void FollowedGame::takeBack(int number)
{
    if (!m_unconfirmed || m_unconfirmed->number != number)
        return;
    m_unconfirmed.reset();
    m_shown.reset();
}

bool FollowedGame::follow(const GameState &state, milliseconds now)
{
    const int movesBefore = movesPlayed(m_confirmed);
    if (state.from > movesBefore || state.clock.has_value() != m_clock.has_value() || !followMoves(state))
        return false;
    const int moves = movesPlayed(m_confirmed);
    const bool forgetsMoves = state.from + static_cast<int>(state.moves.size()) < moves;
    const bool changesEnd = m_end && (state.end != m_end || moves != movesBefore);
    if (forgetsMoves || changesEnd || !isPossibleEnd(state.end, m_confirmed, m_clock.has_value()))
        return false;

    m_isResumed = false;
    m_end = state.end;
    m_drawOffer = state.drawOffer;
    if (m_clock) {
        m_clock.emplace(*state.clock);
        if (moves > 0 && !m_end)
            m_clock->start(lastPosition(m_confirmed).sideToMove(), now);
    }
    m_movedAt = now; // The own clock runs until the host has the move.
    if (m_end) {
        m_confirmed.setResult(resultOf(*m_end, lastPosition(m_confirmed)));
        m_unconfirmed.reset();
        m_shown.reset();
    }
    return true;
}

bool FollowedGame::followMoves(const GameState &state)
{
    for (int i = 0; i < static_cast<int>(state.moves.size()); ++i) {
        const int number = state.from + i;
        if (number < movesPlayed(m_confirmed)) {
            if (!isKnown(number, state))
                return false;
            continue;
        }
        const std::string &uci = state.moves[i];
        const core::Position &position = lastPosition(m_confirmed);
        const bool isOwn = position.sideToMove() == m_ownColor;
        if (isOwn && !m_isResumed && (!m_unconfirmed || m_unconfirmed->uci != uci))
            return false;
        const std::optional<core::Move> move = core::readUci(position, uci);
        const std::optional<core::Game::NodeId> id = move ? m_confirmed.play(*move) : std::nullopt;
        if (!id)
            return false;
        if (m_clock)
            m_confirmed.annotation(*id).clock = state.left[i];
        m_unconfirmed.reset();
        m_shown.reset();
    }
    return true;
}

bool FollowedGame::isKnown(int number, const GameState &state) const
{
    const core::Game::Node &node = m_confirmed.node(m_confirmed.mainLine()[static_cast<std::size_t>(number) + 1]);
    const std::size_t i = static_cast<std::size_t>(number - state.from);
    return core::writeUci(*node.move) == state.moves[i] && (!m_clock || node.annotation.clock == state.left[i]);
}

} // namespace room
