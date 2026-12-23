// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/engine_result.h"

#include "core/notation/uci.h"

Position enginePosition(const core::Game &game, core::Game::NodeId id)
{
    QStringList moves;
    for (int back = game.node(id).position.halfmoveClock(); back > 0 && id != core::Game::kStart; --back) {
        moves.prepend(QString::fromStdString(core::writeUci(*game.node(id).move)));
        id = game.node(id).parent;
    }
    return {QString::fromStdString(game.node(id).position.fen()), moves};
}

core::Score toCore(const Score &score)
{
    if (const Mate *mate = std::get_if<Mate>(&score))
        return core::Mate{mate->moves, mate->byWhite ? core::Color::White : core::Color::Black};
    return core::Centipawns{std::get<Centipawns>(score).value};
}

std::vector<core::Move> movesOf(const core::Position &position, const Variation &variation)
{
    std::vector<core::Move> moves;
    core::Position current = position;
    for (const QString &text : variation.moves) {
        const std::optional<core::Move> move = core::readUci(current, text.toStdString());
        if (!move)
            break;
        moves.push_back(*move);
        current = *current.after(*move);
    }
    return moves;
}

core::Evaluation toEvaluation(const core::Position &position, const Analysis &analysis)
{
    const Variation &best = analysis.variations.constFirst();
    core::Evaluation evaluation{toCore(best.score), movesOf(position, best), std::nullopt};
    if (analysis.variations.size() > 1)
        evaluation.alternative = toCore(analysis.variations.at(1).score);
    return evaluation;
}

Analysis toAnalysis(const core::Evaluation &evaluation)
{
    Score score = Centipawns{0};
    if (const core::Mate *mate = std::get_if<core::Mate>(&evaluation.score))
        score = Mate{mate->moves, mate->winner == core::Color::White};
    Analysis analysis;
    analysis.variations.append({score, {}});
    return analysis;
}
