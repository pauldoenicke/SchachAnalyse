// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <chrono>
#include <optional>
#include <variant>

struct Position {
    QString fen = QStringLiteral("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    // Moves from this position in UCI notation, for example "e2e4" or "e7e8q".
    QStringList moves = {};
};

// Without values the engine searches until stop() or the next search ends it. If several are set,
// whichever is reached first applies.
struct SearchLimit {
    std::optional<int> depth = {};
    std::optional<std::chrono::milliseconds> time = {};
    // Before such a search the engine forgets everything from earlier ones. With one thread and
    // without a time, the result then depends only on the position, the hash size, the number of
    // variations and the version of the engine, not on the device or its load.
    std::optional<quint64> nodes = {};
};

// All scores are from White's point of view, no matter who is to move.
struct Centipawns {
    int value = 0; // positive: White is better
    bool operator==(const Centipawns &) const = default;
};
struct Mate {
    int moves = 0; // 0: the mate is already on the board.
    bool byWhite = false;
    bool operator==(const Mate &) const = default;
};
using Score = std::variant<Centipawns, Mate>;

struct Variation {
    Score score;
    QStringList moves; // empty if the game is already over in this position
};

struct Analysis {
    int depth = 0;
    int selectiveDepth = 0;
    // Best first. Fewer than MultiPV if there are fewer legal moves.
    QList<Variation> variations;
    quint64 nodes = 0;
    quint64 nodesPerSecond = 0;
};
