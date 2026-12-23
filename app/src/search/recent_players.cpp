// SPDX-License-Identifier: GPL-3.0-or-later
#include "search/recent_players.h"

#include "sources/input/username.h"

#include <QSettings>

namespace {

constexpr qsizetype kMaxNames = 5;
const QString kKey = QStringLiteral("search/recentPlayers");

} // namespace

RecentPlayers::RecentPlayers()
{
    for (const QString &name : QSettings().value(kKey).toStringList()) {
        if (isUsername(name) && names_.size() < kMaxNames)
            names_ << name;
    }
}

bool RecentPlayers::add(const QString &name)
{
    if (!names_.isEmpty() && names_.constFirst() == name)
        return false;
    names_.removeIf([&name](const QString &known) { return known.compare(name, Qt::CaseInsensitive) == 0; });
    names_.prepend(name);
    names_.resize(std::min(names_.size(), kMaxNames));
    store();
    return true;
}

bool RecentPlayers::remove(const QString &name)
{
    if (names_.removeAll(name) == 0)
        return false;
    store();
    return true;
}

void RecentPlayers::store() const
{
    QSettings().setValue(kKey, names_);
}
