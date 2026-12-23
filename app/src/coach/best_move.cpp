// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/best_move.h"

#include "coach/move_name.h"
#include "core/notation/uci.h"

#include <QSettings>

namespace {

const auto kShownKey = QStringLiteral("analysis/bestMove");

// Theory and offered pieces are fine, even if the engine prefers another move.
bool wasNotTheBest(MoveEvaluation::Class moveClass)
{
    return moveClass >= MoveEvaluation::Excellent;
}

} // namespace

BestMove *BestMove::create(QQmlEngine *engine, QJSEngine *)
{
    return new BestMove(engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession"),
                        engine->singletonInstance<GameAnalysis *>("SchachAnalyse", "GameAnalysis"));
}

BestMove::BestMove(const GameSession *session, GameAnalysis *analysis, QObject *parent)
    : QObject(parent), session_(session), analysis_(analysis), shown_(QSettings().value(kShownKey, true).toBool())
{
    for (const auto signal : {&GameAnalysis::positionChanged, &GameAnalysis::progressChanged, &GameAnalysis::stateChanged,
                              &GameAnalysis::lockedChanged})
        connect(analysis_, signal, this, &BestMove::update);
    update();
}

void BestMove::setShown(bool shown)
{
    if (shown == shown_)
        return;
    shown_ = shown;
    QSettings().setValue(kShownKey, shown);
    emit shownChanged();
    emit changed();
}

void BestMove::update()
{
    const Move move = find();
    if (move == move_)
        return;
    move_ = move;
    emit changed();
}

BestMove::Move BestMove::find() const
{
    if (analysis_->isLocked())
        return {};
    const MoveEvaluationModel &moves = *analysis_->moves();
    const int node = session_->currentNode();
    const MoveEvaluation played = moves.ofNode(node);
    if (wasNotTheBest(played.moveClass) && played.bestFrom >= 0) {
        const int row = moves.rowOf(node);
        QStringList line;
        for (const core::Move &move : moves.evaluations()[row - 1]->line)
            line << QString::fromStdString(core::writeUci(move));
        return describe(Instead, moves.at(row - 1).node, line);
    }
    // The class will follow. Until then nobody knows which of both meanings is the right one.
    const bool waits = analysis_->state() == GameAnalysis::Running && analysis_->isRated() && !session_->atStart()
        && played.node >= 0 && played.moveClass == MoveEvaluation::Unrated;
    const PositionEvaluation position = analysis_->position();
    if (waits || position.node != node || position.lines.isEmpty())
        return {};
    return describe(Continuation, node, position.lines.constFirst().moves);
}

BestMove::Move BestMove::describe(Kind kind, int node, const QStringList &line) const
{
    const core::Game &game = session_->game();
    const core::Position &position = game.node(static_cast<core::Game::NodeId>(node)).position;
    const std::vector<core::Move> moves = MovePath{node, line}.movesIn(game);
    if (moves.empty())
        return {};
    const core::MoveInPosition best{position, moves.front()};
    const QString text = kind == Instead ? tr("Besser war %1", "%1: move") : tr("Am besten ist %1", "%1: move");
    MoveLinks links(game);
    links.addLine(node, line);
    return {kind, best.move.from.index, best.move.to.index, text.arg(moveName(best)), links.wordsOf(text.arg(markedMove(best)))};
}
