// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/coach.h"

#include "analysis/position_evaluation.h"
#include "coach/explanation_text.h"
#include "coach/move_name.h"
#include "coach/summary_text.h"
#include "core/notation/uci.h"

#include <QCoreApplication>
#include <QEvent>

#include <algorithm>
#include <utility>

namespace {

QString numberedLine(const core::Alternative &better)
{
    Variation variation;
    variation.moves.append(QString::fromStdString(core::writeUci(better.first.move)));
    for (const core::Move &move : better.continuation)
        variation.moves.append(QString::fromStdString(core::writeUci(move)));
    Analysis analysis;
    analysis.variations.append(variation);
    return positionEvaluation(better.first.position, analysis, true).lines.constFirst().text;
}

} // namespace

Coach::Coach(const GameSession *session, const GameAnalysis *analysis, Evaluations evaluations, QObject *parent)
    : QObject(parent), session_(session), analysis_(analysis), evaluations_(std::move(evaluations))
{
    // Not the signals of the session: after a new game, the evaluations belong to the old one for a moment.
    connect(analysis_, &GameAnalysis::positionChanged, this, &Coach::updateComment);
    for (const auto signal : {&GameAnalysis::gameChanged, &GameAnalysis::progressChanged, &GameAnalysis::lockedChanged}) {
        connect(analysis_, signal, this, &Coach::updateSummary);
        connect(analysis_, signal, this, &Coach::updateComment);
    }
    // Only the application is told about a new language, not every object.
    QCoreApplication::instance()->installEventFilter(this);
    updateSummary();
    updateComment();
}

bool Coach::eventFilter(QObject *object, QEvent *event)
{
    if (object == QCoreApplication::instance() && event->type() == QEvent::LanguageChange) {
        updateSummary();
        updateComment();
    }
    return QObject::eventFilter(object, event);
}

bool Coach::isAllowed() const
{
    return !analysis_->isLocked() && session_->game().isFinished();
}

Coach::State Coach::state() const
{
    if (analysis_->isLocked())
        return Locked;
    if (!session_->game().isFinished())
        return NotFinished;
    if (session_->atStart())
        return NoMove;
    if (!session_->game().node(session_->currentNode()).played)
        return TriedOut;
    return comment_.valid && commentNode_ == session_->currentNode() ? Ready : NotEvaluated;
}

void Coach::updateComment()
{
    commentNode_ = session_->currentNode();
    comment_ = isAllowed() ? commentFor(session_->currentNode()) : CoachComment{};
    emit changed();
}

void Coach::updateSummary()
{
    summary_.clear();
    const core::Game &game = session_->game();
    if (const std::optional<core::GameSummary> summary = isAllowed() ? core::summarize(game, evaluations_()) : std::nullopt)
        summary_ = summaryText(game, *summary);
}

CoachComment Coach::commentFor(core::Game::NodeId id) const
{
    const core::Game &game = session_->game();
    const std::vector<core::Game::NodeId> &line = game.mainLine();
    const auto found = std::ranges::find(line, id);
    if (found == line.end())
        return {};
    const std::optional<core::MoveExplanation> explanation = core::explainMove(game, found - line.begin(), evaluations_());
    if (!explanation)
        return {};

    CoachComment comment{.valid = true, .text = explanationText(*explanation),
                         .moveClass = static_cast<MoveEvaluation::Class>(explanation->moveClass),
                         .squares = squaresFor(*explanation), .arrows = arrowsFor(*explanation)};
    if (const std::optional<core::Alternative> &better = explanation->better) {
        comment.betterMove = moveName(better->first);
        comment.betterLine = numberedLine(*better);
        comment.betterFrom = better->first.move.from.index;
        comment.betterTo = better->first.move.to.index;
        comment.betterNode = static_cast<int>(game.node(id).parent);
    }
    return comment;
}
