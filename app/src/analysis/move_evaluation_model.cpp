// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/move_evaluation_model.h"

#include "analysis/engine_result.h"
#include "analysis/position_evaluation.h"

#include <algorithm>

static_assert(static_cast<int>(core::MoveClass::Theory) == MoveEvaluation::Theory
              && static_cast<int>(core::MoveClass::Miss) == MoveEvaluation::Miss
              && static_cast<int>(core::MoveClass::Blunder) == MoveEvaluation::Blunder);

int MoveEvaluationModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

QVariant MoveEvaluationModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid) || role != EvaluationRole)
        return {};
    return QVariant::fromValue(rows_.at(index.row()));
}

QHash<int, QByteArray> MoveEvaluationModel::roleNames() const
{
    return {{EvaluationRole, "evaluation"}};
}

MoveEvaluation MoveEvaluationModel::ofNode(int node) const
{
    const auto found = std::ranges::find(rows_, node, &MoveEvaluation::node);
    return found == rows_.end() ? MoveEvaluation{} : *found;
}

QList<double> MoveEvaluationModel::whitePoints() const
{
    QList<double> points;
    points.reserve(rows_.size());
    for (const MoveEvaluation &row : rows_)
        points << (row.evaluated ? row.whitePoints : -1);
    return points;
}

int MoveEvaluationModel::rowOf(int node) const
{
    auto id = static_cast<core::Game::NodeId>(node);
    while (true) {
        const auto found = std::ranges::find(rows_, static_cast<int>(id), &MoveEvaluation::node);
        if (found != rows_.end())
            return static_cast<int>(found - rows_.begin());
        id = game_->node(id).parent;
    }
}

int MoveEvaluationModel::next(int node, int side, const QList<int> &classes) const
{
    const int size = static_cast<int>(rows_.size());
    const int known = rowOf(node);
    const int start = rows_[known].node == node ? known : qMin(known + 1, size - 1);
    for (int step = 1; step <= size; ++step) {
        const int row = (start + step) % size;
        if (row > 0 && classes.contains(rows_[row].moveClass) && (side < 0 || sideOf(row) == side))
            return rows_[row].node;
    }
    return -1;
}

int MoveEvaluationModel::sideOf(int row) const
{
    // Not from the game, because it may already be another one with fewer moves.
    return (static_cast<int>(firstToMove_) + row - 1) % 2;
}

int MoveEvaluationModel::count(int side, MoveEvaluation::Class moveClass) const
{
    int count = 0;
    const int first = static_cast<int>(firstToMove_) == side ? 1 : 2;
    for (qsizetype row = first; row < rows_.size(); row += 2)
        count += rows_[row].moveClass == moveClass;
    return count;
}

void MoveEvaluationModel::show(const core::Game &game)
{
    // Empty before anybody is notified, because the lock must not leave a chance to read the old results.
    evaluatedCount_ = 0;
    evaluations_.clear();
    for (MoveEvaluation &row : rows_)
        row = {.node = row.node};

    beginResetModel();
    game_ = &game;
    firstToMove_ = game.node(core::Game::kStart).position.sideToMove();
    evaluations_.resize(game.mainLine().size());
    rows_.clear();
    for (const core::Game::NodeId id : game.mainLine())
        rows_.append({.node = static_cast<int>(id)});
    endResetModel();
}

void MoveEvaluationModel::setAnalysis(int row, const Analysis &analysis)
{
    const core::Position &position = game_->node(game_->mainLine()[row]).position;
    std::optional<core::Evaluation> &evaluation = evaluations_[row];
    if (!evaluation)
        ++evaluatedCount_;
    evaluation = toEvaluation(position, analysis);

    MoveEvaluation &shown = rows_[row];
    const Variation &best = analysis.variations.constFirst();
    shown.evaluated = true;
    shown.scoreText = scoreText(best.score);
    shown.whitePoints = ::whitePoints(best.score);
    if (row + 1 < rows_.size()) {
        const PositionEvaluation before = positionEvaluation(
            position, {.variations = {{best.score, best.moves.first(qMin<qsizetype>(best.moves.size(), 1))}}}, true);
        if (!before.lines.isEmpty()) {
            MoveEvaluation &next = rows_[row + 1];
            next.bestMove = before.lines.constFirst().text.section(u' ', -1);
            next.bestFrom = before.lines.constFirst().from;
            next.bestTo = before.lines.constFirst().to;
        }
    }
    // The class of a move also depends on the move before it.
    const int last = qMin(row + 2, static_cast<int>(rows_.size()) - 1);
    for (int affected = row; affected <= last; ++affected)
        review(affected);
    emit dataChanged(index(row), index(last));
}

void MoveEvaluationModel::review(int row)
{
    const std::optional<core::MoveReview> review = core::reviewMove(*game_, row, evaluations_);
    if (!review)
        return;
    MoveEvaluation &shown = rows_[row];
    shown.moveClass = static_cast<MoveEvaluation::Class>(review->moveClass);
    shown.loss = review->loss;
    shown.accuracy = review->accuracy;
}
