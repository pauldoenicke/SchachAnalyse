// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QQmlEngine>
#include <QString>
#include <QStringList>

// What the row next to the board shows about one player.
class Player
{
    Q_GADGET
    QML_VALUE_TYPE(player)
    Q_PROPERTY(QString name MEMBER name FINAL)
    Q_PROPERTY(QString rating MEMBER rating FINAL)
    Q_PROPERTY(QString clock MEMBER clock FINAL)
    Q_PROPERTY(QStringList captured MEMBER captured FINAL)
    Q_PROPERTY(QString capturedText MEMBER capturedText FINAL)
    Q_PROPERTY(int advantage MEMBER advantage FINAL)

public:
    QString name;
    QString rating;
    QString clock; // time left at the shown move, empty if the game has no times
    QStringList captured; // opposing pieces such as bP, the least valuable first
    QString capturedText; // the same for screen readers
    int advantage = 0; // lead in material, 0 for the other side

    bool operator==(const Player &) const = default;
};

Player playerAt(const core::Game &game, core::Game::NodeId id, core::Color color);
