// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"
#include "engine/analysis.h"

#include <QList>
#include <QQmlEngine>
#include <QString>

// One continuation suggested by the engine.
class EvaluationLine
{
    Q_GADGET
    QML_VALUE_TYPE(evaluationLine)
    Q_PROPERTY(QString scoreText MEMBER scoreText FINAL)
    Q_PROPERTY(QString text MEMBER text FINAL)
    Q_PROPERTY(int from MEMBER from FINAL)
    Q_PROPERTY(int to MEMBER to FINAL)
    Q_PROPERTY(QStringList names MEMBER names FINAL)
    Q_PROPERTY(QStringList moves MEMBER moves FINAL)

public:
    QString scoreText = {};
    QString text = {}; // moves with numbers, for example 3. Lb5 a6 4. La4
    QStringList names = {}; // the same, one entry per move: 3. Lb5, a6, 4. La4
    int from = -1; // squares of the first move
    int to = -1;
    QStringList moves = {}; // in UCI notation, for a movePath

    bool operator==(const EvaluationLine &) const = default;
};

// What the engine says about the position on the board.
class PositionEvaluation
{
    Q_GADGET
    QML_VALUE_TYPE(positionEvaluation)
    Q_PROPERTY(bool valid MEMBER valid FINAL)
    Q_PROPERTY(int node MEMBER node FINAL)
    Q_PROPERTY(bool complete MEMBER complete FINAL)
    Q_PROPERTY(int depth MEMBER depth FINAL)
    Q_PROPERTY(QString scoreText MEMBER scoreText FINAL)
    Q_PROPERTY(QString scoreName MEMBER scoreName FINAL)
    Q_PROPERTY(double whitePoints MEMBER whitePoints FINAL)
    Q_PROPERTY(QList<EvaluationLine> lines MEMBER lines FINAL)

public:
    bool valid = false;
    int node = -1; // where the lines begin
    bool complete = false; // otherwise the engine is still searching
    int depth = 0;
    QString scoreText = {};
    QString scoreName = {}; // for screen readers
    double whitePoints = 0.5; // expected points from 0 to 1, for the evaluation bar
    QList<EvaluationLine> lines = {}; // best first, empty if the game is over in this position

    bool operator==(const PositionEvaluation &) const = default;
};

// For White, for example +1,3 or -M4. Mate on the board is M0 or -M0.
QString scoreText(const Score &score);

// In words, for example Matt in 4 für Weiß
QString scoreName(const Score &score);

// Points for White without considering ratings
double whitePoints(const Score &score);

// Expects at least one variation.
PositionEvaluation positionEvaluation(const core::Position &position, const Analysis &analysis, bool complete);
