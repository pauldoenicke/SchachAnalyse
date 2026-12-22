// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "sources/input/chesscom_link.h"

#include <QString>

// What somebody typed or pasted into the one input field
struct Input {
    enum class Kind {
        Empty,
        Username,
        GameLink,
        UnsupportedLink,
        Pgn,
        Fen,
        Unknown,
    };
    Kind kind = Kind::Unknown;
    QString text = {}; // for PGN and FEN: without a byte order mark and with plain spaces
    QString username = {};
    GameLink link = {};
};

// Only decides what the text is meant to be. PGN and FEN can still contain errors.
Input readInput(const QString &text);
