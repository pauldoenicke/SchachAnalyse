// SPDX-License-Identifier: GPL-3.0-or-later
#include "search/search_results.h"

#include "search/game_text.h"
#include "sources/search/game_search.h"

namespace {

QString outcomeKey(GameSummary::Outcome outcome)
{
    switch (outcome) {
    case GameSummary::Win: return QStringLiteral("win");
    case GameSummary::Draw: return QStringLiteral("draw");
    case GameSummary::Loss: return QStringLiteral("loss");
    case GameSummary::Aborted: break;
    }
    return QStringLiteral("aborted");
}

QString joined(QStringList parts)
{
    parts.removeAll(QString());
    // The first space does not break, so that no line begins with the dot.
    return parts.join(QStringLiteral("\u00a0· "));
}

} // namespace

SearchResults::SearchResults(GameSearch *search, QObject *parent) : QIdentityProxyModel(parent), search_(search)
{
    setSourceModel(search);
}

QVariant SearchResults::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid))
        return {};
    const GameSummary &game = search_->summary(index.row());
    switch (role) {
    case OpponentRole: return game.opponent().name;
    case OpponentRatingRole: return game.opponent().rating > 0 ? QString::number(game.opponent().rating) : QString();
    case OutcomeRole: return outcomeKey(game.outcome);
    case ResultRole: return joined({outcomeText(game.outcome), reasonText(game.reason)});
    case PlaysBlackRole: return game.color == GameSummary::Black;
    case DetailsRole: return joined({colorText(game.color), timeControlText(game), dateText(game.endTime.toLocalTime().date()),
                                     game.rated ? QString() : ratingText(GameSummary::Casual)});
    case AccuracyRole: return accuracyText(game);
    case VariantRole: return game.isStandardChess() ? QString() : variantText(game.variant);
    default: return {};
    }
}

QHash<int, QByteArray> SearchResults::roleNames() const
{
    return {
        {OpponentRole, "opponent"}, {OpponentRatingRole, "opponentRating"}, {OutcomeRole, "outcome"},
        {ResultRole, "result"},     {PlaysBlackRole, "playsBlack"},         {DetailsRole, "details"},
        {AccuracyRole, "accuracy"}, {VariantRole, "variant"},
    };
}
