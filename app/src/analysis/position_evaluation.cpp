// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/position_evaluation.h"

#include "analysis/engine_result.h"
#include "core/evaluation/expected_points.h"
#include "game/move_text.h"

#include <QLocale>

#include <cstdlib>

namespace {

EvaluationLine toLine(const core::Position &position, const Variation &variation)
{
    EvaluationLine line{.scoreText = scoreText(variation.score)};
    // A game of its own, because moveText() reads the moves of a game.
    core::Game game(position);
    core::Game::NodeId id = core::Game::kStart;
    QStringList words;
    for (const core::Move &move : movesOf(position, variation)) {
        const core::Position &before = game.node(id).position;
        const QString number = QString::number(before.fullmoveNumber());
        if (before.sideToMove() == core::Color::White)
            words << number + u'.';
        else if (id == core::Game::kStart)
            words << number + u'…';
        if (id == core::Game::kStart) {
            line.from = move.from.index;
            line.to = move.to.index;
        }
        id = *game.explore(id, move);
        words << moveText(game, id);
    }
    line.text = words.join(u' ');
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

double whitePoints(const Score &score)
{
    return core::expectedPoints(toCore(score), core::Color::White);
}

PositionEvaluation positionEvaluation(const core::Position &position, const Analysis &analysis, bool complete)
{
    const Score &score = analysis.variations.constFirst().score;
    PositionEvaluation evaluation{.valid = true, .complete = complete, .depth = analysis.depth,
                                  .scoreText = scoreText(score), .whitePoints = whitePoints(score)};
    for (const Variation &variation : analysis.variations) {
        if (!variation.moves.isEmpty())
            evaluation.lines.append(toLine(position, variation));
    }
    return evaluation;
}
