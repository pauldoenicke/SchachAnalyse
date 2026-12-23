// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "analysis/move_evaluation_model.h"
#include "coach/board_hints.h"
#include "coach/move_links.h"

#include <QQmlEngine>
#include <QString>

// What the coach says about one move of the game.
class CoachComment
{
    Q_GADGET
    QML_VALUE_TYPE(coachComment)
    Q_PROPERTY(bool valid MEMBER valid FINAL)
    Q_PROPERTY(QString text MEMBER text FINAL)
    Q_PROPERTY(QList<CoachWord> words MEMBER words FINAL)
    Q_PROPERTY(MoveEvaluation::Class moveClass MEMBER moveClass FINAL)
    Q_PROPERTY(QList<int> squares MEMBER squares FINAL)
    Q_PROPERTY(QList<CoachArrow> arrows MEMBER arrows FINAL)
    Q_PROPERTY(QString betterMove MEMBER betterMove FINAL)
    Q_PROPERTY(QString betterLine MEMBER betterLine FINAL)
    Q_PROPERTY(int betterFrom MEMBER betterFrom FINAL)
    Q_PROPERTY(int betterTo MEMBER betterTo FINAL)
    Q_PROPERTY(int betterNode MEMBER betterNode FINAL)
    Q_PROPERTY(MovePath betterPath MEMBER betterPath FINAL)

public:
    bool valid = false; // Everything else is only set if this is true.
    QString text = {}; // at most three sentences
    QList<CoachWord> words = {}; // the same with its moves
    MoveEvaluation::Class moveClass = MoveEvaluation::Unrated;

    // For the board after the move, from 0 for a1 to 63 for h8
    QList<int> squares = {};
    QList<CoachArrow> arrows = {};

    // Only for weak moves
    QString betterMove = {}; // for example Sf3
    QString betterLine = {}; // with the continuation: 3. Sf3 Sc6 4. Lb5
    int betterFrom = -1;
    int betterTo = -1;
    int betterNode = -1; // position before the move where the better line begins
    MovePath betterPath = {}; // to the position after the better move, for GameSession.follow()

    bool operator==(const CoachComment &) const = default;
};
