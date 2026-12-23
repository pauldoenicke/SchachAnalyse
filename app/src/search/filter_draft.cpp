// SPDX-License-Identifier: GPL-3.0-or-later
#include "search/filter_draft.h"

#include "search/game_text.h"

#include <QCoreApplication>

#include <array>

namespace {

struct Option {
    int flag;
    QString text;
};

struct Group {
    int GameFilter::*flags;
    QString title;
    QList<Option> options;
};

template<typename T>
QList<Option> optionsOf(std::initializer_list<T> values, QString (*text)(T))
{
    QList<Option> options;
    for (const T value : values)
        options.append({value, text(value)});
    return options;
}

QList<Group> filterGroups()
{
    return {
        {&GameFilter::outcomes, FilterDraft::tr("Ergebnis"),
         optionsOf({GameSummary::Win, GameSummary::Draw, GameSummary::Loss, GameSummary::Aborted}, outcomeText)},
        {&GameFilter::colors, FilterDraft::tr("Farbe"), optionsOf({GameSummary::White, GameSummary::Black}, colorText)},
        {&GameFilter::timeClasses, FilterDraft::tr("Bedenkzeit"),
         optionsOf({GameSummary::Bullet, GameSummary::Blitz, GameSummary::Rapid, GameSummary::Daily}, timeClassText)},
        {&GameFilter::ratings, FilterDraft::tr("Wertung"), optionsOf({GameSummary::Rated, GameSummary::Casual}, ratingText)},
    };
}

} // namespace

void FilterDraft::setOpponent(const QString &opponent)
{
    if (opponent == filter_.opponent)
        return;
    filter_.opponent = opponent;
    emit changed();
}

void FilterDraft::setFrom(const QString &from)
{
    if (from == from_)
        return;
    from_ = from;
    problem_.clear();
    emit changed();
}

void FilterDraft::setTo(const QString &to)
{
    if (to == to_)
        return;
    to_ = to;
    problem_.clear();
    emit changed();
}

QVariantList FilterDraft::groups() const
{
    QVariantList groups;
    for (const Group &group : filterGroups()) {
        QVariantList options;
        for (const Option &option : group.options) {
            options.append(QVariantMap{{"text", option.text}, {"flag", option.flag},
                                       {"chosen", (filter_.*group.flags & option.flag) != 0}});
        }
        groups.append(QVariantMap{{"title", group.title}, {"options", options}});
    }
    return groups;
}

void FilterDraft::toggle(int group, int flag)
{
    toggleFilter(filter_, group, flag);
    emit groupsChanged();
}

void FilterDraft::showLastDays(int days)
{
    setFrom(dateText(QDate::currentDate().addDays(-days)));
    setTo({});
}

void FilterDraft::clear()
{
    setFilter({});
}

void FilterDraft::setFilter(const GameFilter &filter)
{
    filter_ = filter;
    from_ = dateText(filter.from);
    to_ = dateText(filter.to);
    problem_.clear();
    emit changed();
    emit groupsChanged();
}

std::optional<GameFilter> FilterDraft::readFilter()
{
    GameFilter filter = filter_;
    filter.opponent = filter.opponent.trimmed();
    filter.from = readDate(from_);
    filter.to = readDate(to_);
    for (const auto &[text, date] : {std::pair(from_, filter.from), std::pair(to_, filter.to)}) {
        if (!text.trimmed().isEmpty() && !date.isValid()) {
            setProblem(tr("„%1“ ist kein Datum. Schreibe es zum Beispiel so: %2").arg(text.trimmed(), dateText(QDate::currentDate())));
            return std::nullopt;
        }
    }
    if (filter.from.isValid() && filter.to.isValid() && filter.from > filter.to) {
        setProblem(tr("Der Zeitraum endet vor seinem Anfang. Vertausche die beiden Tage."));
        return std::nullopt;
    }
    return filter;
}

void FilterDraft::setProblem(const QString &problem)
{
    problem_ = problem;
    emit changed();
}

QVariantList quickFilters(const GameFilter &filter)
{
    QVariantList quick;
    const QList<Group> groups = filterGroups();
    for (int group = 0; group < groups.size(); ++group) {
        if (groups[group].flags == &GameFilter::ratings)
            continue;
        for (const Option &option : groups[group].options) {
            // Rare, only in the sheet
            if (groups[group].flags == &GameFilter::outcomes && option.flag == GameSummary::Aborted)
                continue;
            quick.append(QVariantMap{{"text", option.text}, {"group", group}, {"flag", option.flag},
                                     {"chosen", (filter.*groups[group].flags & option.flag) != 0}});
        }
    }
    return quick;
}

void toggleFilter(GameFilter &filter, int group, int flag)
{
    filter.*filterGroups().at(group).flags ^= flag;
}

GameFilter withoutQuickFilters(GameFilter filter)
{
    filter.opponent.clear();
    filter.outcomes &= GameSummary::Aborted;
    filter.colors = 0;
    filter.timeClasses = 0;
    return filter;
}

int filterCount(const GameFilter &filter)
{
    int count = !filter.opponent.trimmed().isEmpty() + (filter.from.isValid() || filter.to.isValid());
    for (const Group &group : filterGroups()) {
        for (const Option &option : group.options)
            count += (filter.*group.flags & option.flag) != 0;
    }
    return count;
}

QStringList filterTexts(const GameFilter &filter)
{
    QStringList texts;
    if (const QString opponent = filter.opponent.trimmed(); !opponent.isEmpty())
        texts << FilterDraft::tr("Gegner „%1“").arg(opponent);
    for (const Group &group : filterGroups()) {
        QStringList chosen;
        for (const Option &option : group.options) {
            if (filter.*group.flags & option.flag)
                chosen << option.text;
        }
        if (!chosen.isEmpty())
            texts << chosen.join(QStringLiteral(", "));
    }
    if (filter.from.isValid() && filter.to.isValid())
        texts << FilterDraft::tr("%1 bis %2").arg(dateText(filter.from), dateText(filter.to));
    else if (filter.from.isValid())
        texts << FilterDraft::tr("ab %1").arg(dateText(filter.from));
    else if (filter.to.isValid())
        texts << FilterDraft::tr("bis %1").arg(dateText(filter.to));
    return texts;
}
