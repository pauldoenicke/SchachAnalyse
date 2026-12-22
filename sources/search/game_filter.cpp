// SPDX-License-Identifier: GPL-3.0-or-later
#include "sources/search/game_filter.h"

namespace {

bool allows(int flags, int flag)
{
    return flags == 0 || (flags & flag);
}

} // namespace

bool GameFilter::accepts(const GameSummary &game) const
{
    const QDate date = game.endTime.toLocalTime().date();
    return allows(outcomes, game.outcome) && allows(colors, game.color)
        && allows(timeClasses, game.timeClass)
        && allows(ratings, game.rated ? GameSummary::Rated : GameSummary::Casual)
        && (!from.isValid() || date >= from) && (!to.isValid() || date <= to)
        && game.opponent().name.contains(opponent.trimmed(), Qt::CaseInsensitive);
}
