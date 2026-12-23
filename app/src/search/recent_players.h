// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

// The names that were searched last, newest first. They are only stored on this device.
class RecentPlayers
{
public:
    RecentPlayers();

    const QStringList &names() const { return names_; }
    // Both return whether something has changed.
    bool add(const QString &name);
    bool remove(const QString &name);

private:
    void store() const;

    QStringList names_;
};
