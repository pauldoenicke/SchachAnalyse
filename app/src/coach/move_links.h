// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/reason.h"
#include "game/move_path.h"

#include <QHash>
#include <QList>
#include <QQmlEngine>
#include <QString>

// One word of a text of the coach. A move that can be shown and played is separate from what surrounds it.
class CoachWord
{
    Q_GADGET
    QML_VALUE_TYPE(coachWord)
    Q_PROPERTY(QString before MEMBER before FINAL)
    Q_PROPERTY(QString move MEMBER move FINAL)
    Q_PROPERTY(QString after MEMBER after FINAL)
    Q_PROPERTY(MovePath path MEMBER path FINAL)

public:
    QString before = {}; // the whole word if there is no move
    QString move = {};
    QString after = {}; // for example a comma
    MovePath path = {};

    bool operator==(const CoachWord &) const = default;
};

// The name together with an invisible mark, so that MoveLinks finds the move behind it. A name alone is ambiguous:
// "e5" can also be a square, and both sides may play Sxd5.
QString markedMove(const core::MoveInPosition &move);

// Finds the moves of a text in the game and in the lines of the engine. A move that is on none of them, such as a
// threat, stays a mere word, because nobody could play it.
class MoveLinks
{
public:
    explicit MoveLinks(const core::Game &game) : game_(game) { }

    // Every move of the line
    void addLine(int node, const QStringList &moves);
    // The move that led to this position of the game
    void addNode(int node);

    QList<CoachWord> wordsOf(const QString &markedText) const;

private:
    const core::Game &game_;
    QHash<QString, MovePath> paths_;
};
