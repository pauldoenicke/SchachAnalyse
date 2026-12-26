// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/kept_game.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

// What comes back when the app is started again on a phone
struct StoredSession
{
    std::vector<KeptGame> games; // The first one is on the board, the others wait below it.
    QString view; // as in Main.qml
    bool flipped = false; // Black is at the lower side.
};

// What the file contained. Both can be true: some games are back, but not all.
struct RestoredSession
{
    StoredSession session;
    bool isWhole = true; // Also if there was nothing. Otherwise the file still has something that is not in session.
};

// One file that only the app can read, and next to it the number of starts that have not succeeded yet. A file that
// could not be restored completely is put aside and never overwritten, because it may be the only copy of a game.
class SessionStore
{
public:
    explicit SessionStore(const QString &folder) : folder_(folder) { }

    RestoredSession load() const;
    // Replaces the file at once. Returns false if it still has the old content.
    bool save(const QByteArray &content) const;
    // Empty if it is too large
    static QByteArray write(const StoredSession &session);

    // Call it before anything of the file is used. Returns false if the last starts have all failed. Then the file
    // may be the reason, so it should not be used, but put aside.
    bool beginStart() const;
    void confirmStart() const;

    // Moves the file to a name of its own and returns that. Empty if it is still in its place. Of the older ones that
    // are certain to contain nothing unsaved, only a few stay.
    QString putAside() const;
    QStringList filesAside() const; // Oldest first
    // Every game of such a file that can be found in it, as PGN for the user to load. May be empty.
    // Nothing if the file cannot be read now.
    std::optional<QStringList> gamesAside(const QString &name) const;
    // For good. Returns false if the file is still there.
    bool deleteAside(const QString &name) const;

private:
    QString file() const;
    QString startsFile() const;

    QString folder_;
};
