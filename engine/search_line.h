// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QStringList>

// One line of intermediate output, reported by Stockfish per variation. The score is still from
// the point of view of the side to move.
struct SearchLine {
    int depth = 0;
    int selectiveDepth = 0;
    int index = 1; // rank of the variation, starting at 1
    bool isMate = false;
    int score = 0; // centipawns or moves until mate
    bool isBound = false; // The score is only a bound.
    QStringList moves;
    quint64 nodes = 0;
    quint64 nodesPerSecond = 0;
};
