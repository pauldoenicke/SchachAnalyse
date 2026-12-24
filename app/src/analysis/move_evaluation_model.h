// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/evaluation/game_review.h"
#include "engine/analysis.h"

#include <QAbstractListModel>
#include <QQmlEngine>

#include <optional>
#include <vector>

// What the analysis says about one position of the game and the move that led to it.
class MoveEvaluation
{
    Q_GADGET
    QML_VALUE_TYPE(moveEvaluation)
    Q_PROPERTY(int node MEMBER node FINAL)
    Q_PROPERTY(bool evaluated MEMBER evaluated FINAL)
    Q_PROPERTY(QString scoreText MEMBER scoreText FINAL)
    Q_PROPERTY(double whitePoints MEMBER whitePoints FINAL)
    Q_PROPERTY(QString bestMove MEMBER bestMove FINAL)
    Q_PROPERTY(int bestFrom MEMBER bestFrom FINAL)
    Q_PROPERTY(int bestTo MEMBER bestTo FINAL)
    Q_PROPERTY(MoveEvaluation::Class moveClass MEMBER moveClass FINAL)
    Q_PROPERTY(double loss MEMBER loss FINAL)
    Q_PROPERTY(double accuracy MEMBER accuracy FINAL)

public:
    // Same order as core::MoveClass. Unrated: not analyzed yet, or the game is not finished.
    enum Class { Unrated = -1, Theory, Brilliant, Great, Best, Excellent, Good, Inaccuracy, Mistake, Miss, Blunder };
    Q_ENUM(Class)

    int node = -1; // for GameSession.goTo()
    bool evaluated = false; // The following two are only valid if this is true.
    QString scoreText = {};
    double whitePoints = 0.5;

    QString bestMove = {}; // what the engine would have played instead, empty if unknown
    int bestFrom = -1;
    int bestTo = -1;

    Class moveClass = Unrated;
    double loss = -1; // expected points from 0 to 1, -1 if unrated
    double accuracy = -1; // from 0 to 100, -1 if unrated

    bool operator==(const MoveEvaluation &) const = default;
};

namespace MoveEvaluationForeign {
Q_NAMESPACE
QML_NAMED_ELEMENT(MoveEvaluation)
QML_FOREIGN_NAMESPACE(MoveEvaluation)
} // namespace MoveEvaluationForeign

// The positions of the main line with their evaluation. Row 0 is the start, row n the position after move n.
class MoveEvaluationModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("GameAnalysis provides the moves.")

public:
    enum Role { EvaluationRole = Qt::UserRole + 1 };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Moves outside the main line are never evaluated.
    Q_INVOKABLE MoveEvaluation ofNode(int node) const;
    // Row with this position. For a variation, the row where it leaves the game.
    Q_INVOKABLE int rowOf(int node) const;
    Q_INVOKABLE MoveEvaluation at(int row) const { return rows_.value(row); }
    // Points for White in every row, -1 without an evaluation. Much faster than asking for each row.
    Q_INVOKABLE QList<double> whitePoints() const;
    // The next move of one of these classes after the node, starting again at the beginning. -1 if there is none.
    // In a variation, the move of the game that it replaces counts as the current one.
    // side: 0 for White, 1 for Black, -1 for both
    Q_INVOKABLE int next(int node, int side, const QList<int> &classes) const;
    // side: 0 for White, 1 for Black
    Q_INVOKABLE int count(int side, MoveEvaluation::Class moveClass) const;

    // Starts again without evaluations. The game must stay alive until the next call. If it is replaced before,
    // only show() and what QML can call are allowed.
    void show(const core::Game &game);
    void setAnalysis(int row, const Analysis &analysis);
    int evaluatedCount() const { return evaluatedCount_; }
    // One entry per row. Only valid until the next call of show().
    core::Evaluations evaluations() const { return evaluations_; }
    core::GameAccuracy accuracy() const { return core::reviewAccuracy(*game_, evaluations_); }

private:
    int sideOf(int row) const; // who made the move that led to this position
    void review(int row);

    const core::Game *game_ = nullptr;
    std::vector<std::optional<core::Evaluation>> evaluations_;
    QList<MoveEvaluation> rows_;
    core::Color firstToMove_ = core::Color::White;
    int evaluatedCount_ = 0;
};
