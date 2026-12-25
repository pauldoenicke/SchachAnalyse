// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/kept_game.h"

#include <QByteArray>
#include <QString>

#include <optional>
#include <vector>

// What comes back when the app is started again on a phone
struct StoredSession
{
    std::vector<KeptGame> games; // The first one is on the board, the others wait below it.
    QString view; // as in Main.qml
    bool flipped = false; // Black is at the lower side.
};

// One file that only the app can read, and next to it the number of starts that have not succeeded yet.
class SessionStore
{
public:
    explicit SessionStore(const QString &folder) : folder_(folder) { }

    // Whatever is incomplete, damaged, too large or of another version counts as nothing.
    std::optional<StoredSession> load() const;
    // Replaces the file at once. Returns false if it still has the old content.
    bool save(const QByteArray &content) const;
    // Empty if it is too large
    static QByteArray write(const StoredSession &session);

    // Call it before anything of the file is used. Returns false if the last starts have all failed. Then the file is
    // put aside, because it may be the reason.
    bool beginStart() const;
    void confirmStart() const;

private:
    QString file() const;
    QString startsFile() const;

    QString folder_;
};
