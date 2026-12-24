// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/rules/live_game.h"

#include "core/notation/uci.h"

namespace room {

LiveGame::LiveGame(const std::optional<TimeControl> &control) : m_control(control)
{
    if (control)
        m_clock.emplace(ClockTimes{control->initial, control->initial});
}

std::optional<milliseconds> LiveGame::deadline() const
{
    return m_clock ? m_clock->deadline() : std::nullopt;
}

bool LiveGame::play(core::Color color, int moveNumber, std::string_view uci, milliseconds now)
{
    if (!isRunning(now) || moveNumber != movesPlayed(m_game) || lastPosition(m_game).sideToMove() != color)
        return false;
    const std::optional<core::Move> move = core::readUci(lastPosition(m_game), uci);
    if (!move)
        return false;
    const std::optional<core::Game::NodeId> id = m_game.play(*move);
    if (!id)
        return false;

    if (m_clock) {
        m_clock->stop(now);
        if (moveNumber > 0)
            m_clock->add(color, m_control->increment);
        m_game.annotation(*id).clock = m_clock->left(color, now);
        m_clock->start(otherColor(color), now);
    }
    if (m_drawOffer == otherColor(color))
        m_drawOffer.reset();
    if (const std::optional<GameEnd> end = endOnBoard(m_game))
        finish(*end, now);
    return true;
}

void LiveGame::resign(core::Color color, milliseconds now)
{
    giveUp({EndReason::Resignation, color}, now);
}

void LiveGame::abandon(const std::optional<core::Color> &loser, milliseconds now)
{
    giveUp({EndReason::Abandoned, loser}, now);
}

void LiveGame::agreeToDraw(core::Color color, milliseconds now)
{
    if (!isRunning(now))
        return;
    if (m_drawOffer == otherColor(color))
        finish({EndReason::DrawAgreement}, now);
    else
        m_drawOffer = color;
}

void LiveGame::declineDraw(core::Color color, milliseconds now)
{
    if (isRunning(now) && m_drawOffer == otherColor(color))
        m_drawOffer.reset();
}

void LiveGame::claimDraw(core::Color color, milliseconds now)
{
    if (!isRunning(now) || lastPosition(m_game).sideToMove() != color)
        return;
    if (const std::optional<GameEnd> draw = claimableDraw(m_game))
        finish(*draw, now);
}

void LiveGame::checkTime(milliseconds now)
{
    const std::optional<milliseconds> end = deadline();
    if (end && now >= *end)
        finish({EndReason::Time, lastPosition(m_game).sideToMove()}, now);
}

bool LiveGame::isRunning(milliseconds now)
{
    checkTime(now);
    return !m_end;
}

void LiveGame::giveUp(const GameEnd &end, milliseconds now)
{
    if (isRunning(now))
        finish(haveBothMoved(m_game) ? end : GameEnd{EndReason::Aborted}, now);
}

void LiveGame::finish(const GameEnd &end, milliseconds now)
{
    m_end = end;
    m_drawOffer.reset();
    if (m_clock)
        m_clock->stop(now);
    m_game.setResult(resultOf(end, lastPosition(m_game)));
}

} // namespace room
