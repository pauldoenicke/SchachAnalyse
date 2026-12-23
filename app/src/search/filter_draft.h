// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/search/game_filter.h"

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

#include <optional>

// The filter while the user changes it. It only takes effect when PlayerSearch applies it, so that
// not every tap starts requests.
class FilterDraft : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("PlayerSearch provides the draft.")
    Q_PROPERTY(QString opponent READ opponent WRITE setOpponent NOTIFY changed FINAL)
    // Typed dates, not necessarily valid
    Q_PROPERTY(QString from READ from WRITE setFrom NOTIFY changed FINAL)
    Q_PROPERTY(QString to READ to WRITE setTo NOTIFY changed FINAL)
    // What is wrong with the dates, empty if nothing
    Q_PROPERTY(QString problem READ problem NOTIFY changed FINAL)
    // Everything with a fixed choice: list of {title, options: list of {text, flag, chosen}}
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged FINAL)

public:
    using QObject::QObject;

    QString opponent() const { return filter_.opponent; }
    void setOpponent(const QString &opponent);
    QString from() const { return from_; }
    void setFrom(const QString &from);
    QString to() const { return to_; }
    void setTo(const QString &to);
    QString problem() const { return problem_; }
    QVariantList groups() const;

    Q_INVOKABLE void toggle(int group, int flag);
    // Sets the dates to the time from so many days ago until now.
    Q_INVOKABLE void showLastDays(int days);
    Q_INVOKABLE void clear();

    void setFilter(const GameFilter &filter);
    // Nothing if a date is not usable. problem() then tells why.
    std::optional<GameFilter> readFilter();

signals:
    void changed();
    void groupsChanged();

private:
    void setProblem(const QString &problem);

    GameFilter filter_; // without the dates
    QString from_;
    QString to_;
    QString problem_;
};

// The choices that are always visible above the list: list of {text, group, flag, chosen}
QVariantList quickFilters(const GameFilter &filter);
// group and flag as in quickFilters() and FilterDraft::groups()
void toggleFilter(GameFilter &filter, int group, int flag);
// What is left without the name of the opponent and quickFilters()
GameFilter withoutQuickFilters(GameFilter filter);
// Every chosen option, the opponent and the dates count as one.
int filterCount(const GameFilter &filter);

// All restrictions of the filter in words, for example "Sieg, Remis" and "ab 01.05.2020"
QStringList filterTexts(const GameFilter &filter);
