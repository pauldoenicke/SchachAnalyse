// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <optional>

struct GameLink {
    enum class Kind { Live, Daily }; // Both count their games separately.
    Kind kind = Kind::Live;
    QString id; // a number or a UUID in lower case
    QString username = {}; // of a participant, if the link contains it

    bool hasUuid() const { return id.contains(u'-'); }
    bool operator==(const GameLink &) const = default;
};

struct ChessComLink {
    std::optional<GameLink> game = {};
    QString username = {}; // for links to a profile or an archive
};

// Expects a complete link, https:// may be missing. Returns nothing if it leads to neither a game nor
// a player on Chess.com.
std::optional<ChessComLink> readChessComLink(const QString &text);

// Accepts a number or a UUID.
bool isGameId(const QString &text);
