// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QQmlEngine>
#include <QStringList>

#include <vector>

// Way to a position that can be shown and played: the first moves of a line that begins somewhere in the game.
// The line itself does not have to be part of the game.
class MovePath
{
    Q_GADGET
    QML_VALUE_TYPE(movePath)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(int node MEMBER node FINAL)
    Q_PROPERTY(QStringList moves MEMBER moves FINAL)
    Q_PROPERTY(int count MEMBER count FINAL)

public:
    int node = -1; // position of the game where the line begins, -1 for no path at all
    QStringList moves = {}; // the whole line in UCI notation
    int count = 0; // so many of them lead to the position, 0 for the node itself

    // Does it exist in this game, and are the moves on the way legal?
    bool leadsThrough(const core::Game &game) const;
    // As far as they are legal
    std::vector<core::Move> movesIn(const core::Game &game) const;

    bool operator==(const MovePath &) const = default;
};
