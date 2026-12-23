// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/position_evaluation.h"

#include "analysis/engine_result.h"
#include "core/evaluation/expected_points.h"
#include "core/notation/uci.h"
#include "game/move_text.h"

#include <QCoreApplication>
#include <QLocale>

#include <cstdlib>

namespace {

EvaluationLine toLine(const core::Position &position, const Variation &variation)
{
    EvaluationLine line{.scoreText = scoreText(variation.score)};
    // A game of its own, because moveText() reads the moves of a game.
    core::Game game(position);
    core::Game::NodeId id = core::Game::kStart;
    for (const core::Move &move : movesOf(position, variation)) {
        const core::Position &before = game.node(id).position;
        const QString number = QString::number(before.fullmoveNumber());
        const QString prefix = before.sideToMove() == core::Color::White ? number + QStringLiteral(". ")
            : id == core::Game::kStart ? number + QStringLiteral("… ") : QString();
        if (id == core::Game::kStart) {
            line.from = move.from.index;
            line.to = move.to.index;
        }
        id = *game.explore(id, move);
        line.names << prefix + moveText(game, id);
        line.moves << QString::fromStdString(core::writeUci(move));
    }
    line.text = line.names.join(u' ');
    return line;
}

} // namespace

QString scoreText(const Score &score)
{
    if (const Mate *mate = std::get_if<Mate>(&score))
        return (mate->byWhite ? QStringLiteral("M%1") : QStringLiteral("-M%1")).arg(mate->moves);
    // Rounded first, so that there is no -0,0.
    const int tenths = qRound(std::get<Centipawns>(score).value / 10.0);
    const QString text = QLocale(QLocale::German).toString(std::abs(tenths) / 10.0, 'f', 1);
    return tenths == 0 ? text : (tenths > 0 ? u'+' : u'-') + text;
}

QString scoreName(const Score &score)
{
    const Mate *mate = std::get_if<Mate>(&score);
    if (!mate)
        return QCoreApplication::translate("Score", "Bewertung %1").arg(scoreText(score));
    if (mate->moves == 0) {
        return mate->byWhite ? QCoreApplication::translate("Score", "Matt, Weiß gewinnt")
                             : QCoreApplication::translate("Score", "Matt, Schwarz gewinnt");
    }
    return (mate->byWhite ? QCoreApplication::translate("Score", "Matt in %1 für Weiß")
                          : QCoreApplication::translate("Score", "Matt in %1 für Schwarz")).arg(mate->moves);
}

double whitePoints(const Score &score)
{
    return core::expectedPoints(toCore(score), core::Color::White);
}

PositionEvaluation positionEvaluation(const core::Position &position, const Analysis &analysis, bool complete)
{
    const Score &score = analysis.variations.constFirst().score;
    PositionEvaluation evaluation{.valid = true, .complete = complete, .depth = analysis.depth,
                                  .scoreText = scoreText(score), .scoreName = scoreName(score),
                                  .whitePoints = whitePoints(score)};
    for (const Variation &variation : analysis.variations) {
        if (!variation.moves.isEmpty())
            evaluation.lines.append(toLine(position, variation));
    }
    return evaluation;
}
