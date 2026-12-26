// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"
#include "core/rules/piece.h"
#include "room/participant/access.h"

#include <QString>

#include <optional>

// What the app has to remember about a running game, so that it is locked again from the first moment after a crash,
// and the player can come back.
struct StoredSeat
{
    room::Access access; // secret, so it never belongs in a log
    bool isHost = false; // The room was in this app and is gone together with it.
    core::Color color = core::Color::White;
    core::Game game = core::Game(); // as far as it was known
    bool resigns = false; // The friend may not know it yet.
};

// One file that only the user can read. In the browser, it is part of the settings of the page.
class SeatStore
{
public:
    explicit SeatStore(const QString &folder) : folder_(folder) { }

    // Whatever is incomplete or damaged counts as nothing and is removed.
    std::optional<StoredSeat> load() const;
    // Returns false if the old content is still there.
    bool save(const StoredSeat &seat) const;
    // Tries whether there is space for a long game, without touching the seat.
    bool canSave() const;
    void remove() const;

private:
    QString file() const;

    QString folder_;
};
