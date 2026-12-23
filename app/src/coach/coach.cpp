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

QStringList uciOf(const std::vector<core::Move> &moves)
{
    QStringList texts;
    for (const core::Move &move : moves)
        texts.append(QString::fromStdString(core::writeUci(move)));
    return texts;
}

QStringList movesOf(const core::Alternative &better)
{
    return uciOf({better.first.move}) + uciOf(better.continuation);
}

QString numberedLine(const core::Alternative &better)
{
    Analysis analysis;
    analysis.variations.append({Centipawns{0}, movesOf(better)});
    return positionEvaluation(better.first.position, analysis, true).lines.constFirst().text;
}

} // namespace

Coach *Coach::create(QQmlEngine *engine, QJSEngine *)
{
    const auto *session = engine->singletonInstance<GameSession *>("SchachAnalyse", "GameSession");
    auto *analysis = engine->singletonInstance<GameAnalysis *>("SchachAnalyse", "GameAnalysis");
    return new Coach(session, analysis, [analysis] { return analysis->moves()->evaluations(); });
}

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
    const int node = session_->currentNode();
    const CoachComment comment = isAllowed() ? commentFor(node) : CoachComment{};
    // The engine reports many times about the same position. Whoever is reading or pointing at a move must not
    // notice that.
    const bool same = node == commentNode_ && comment == comment_ && summary_ == shownSummary_;
    commentNode_ = node;
    comment_ = comment;
    shownSummary_ = summary_;
    if (const State now = state(); !same || now != shownState_) {
        shownState_ = now;
        emit changed();
    }
}

void Coach::updateSummary()
{
    summary_.clear();
    summaryWords_.clear();
    const core::Game &game = session_->game();
    if (const std::optional<core::GameSummary> summary = isAllowed() ? core::summarize(game, evaluations_()) : std::nullopt) {
        summary_ = summaryText(game, *summary);
        MoveLinks links(game);
        if (summary->keyMoment)
            links.addNode(static_cast<int>(game.mainLine()[summary->keyMoment->ply]));
        summaryWords_ = links.wordsOf(summaryText(game, *summary, markedMove));
    }
}

CoachComment Coach::commentFor(core::Game::NodeId id) const
{
    const core::Game &game = session_->game();
    const std::vector<core::Game::NodeId> &line = game.mainLine();
    const auto found = std::ranges::find(line, id);
    if (found == line.end())
        return {};
    const core::Evaluations evaluations = evaluations_();
    const std::size_t ply = found - line.begin();
    const std::optional<core::MoveExplanation> explanation = core::explainMove(game, ply, evaluations);
    if (!explanation)
        return {};

    CoachComment comment{.valid = true, .text = explanationText(*explanation),
                         .moveClass = static_cast<MoveEvaluation::Class>(explanation->moveClass),
                         .squares = squaresFor(*explanation), .arrows = arrowsFor(*explanation)};
    MoveLinks links(game);
    links.addLine(static_cast<int>(id), uciOf(evaluations[ply]->line));
    if (const std::optional<core::Alternative> &better = explanation->better) {
        comment.betterMove = moveName(better->first);
        comment.betterLine = numberedLine(*better);
        comment.betterFrom = better->first.move.from.index;
        comment.betterTo = better->first.move.to.index;
        comment.betterNode = static_cast<int>(game.node(id).parent);
        comment.betterPath = {comment.betterNode, movesOf(*better), 1};
        links.addLine(comment.betterNode, comment.betterPath.moves);
    }
    comment.words = links.wordsOf(explanationText(*explanation, markedMove));
    return comment;
}
