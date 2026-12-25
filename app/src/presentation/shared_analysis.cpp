// SPDX-License-Identifier: GPL-3.0-or-later
#include "presentation/shared_analysis.h"

#include "analysis/engine_result.h"
#include "core/notation/uci.h"
#include "presentation/shared_board.h"

#include <algorithm>

namespace {

room::SharedScore sharedScore(const Score &score)
{
    if (const Mate *mate = std::get_if<Mate>(&score))
        return {true, std::clamp(mate->moves, 0, room::kLongestMate), mate->byWhite};
    return {false, std::clamp(std::get<Centipawns>(score).value, -room::kHighestCentipawns, room::kHighestCentipawns)};
}

Score scoreOf(const room::SharedScore &score)
{
    if (score.isMate)
        return Mate{score.value, score.whiteMates};
    return Centipawns{score.value};
}

} // namespace

std::optional<room::SharedEvaluation> sharedEvaluation(const core::Game &game, core::Game::NodeId node,
                                                       const Analysis &analysis, bool forGame)
{
    std::optional<SharedPlace> place = sharedPlace(game, node);
    if (!place || analysis.variations.isEmpty() || (forGame && !place->line.empty()))
        return std::nullopt;
    room::SharedEvaluation evaluation{place->ply, std::move(place->line), forGame,
                                      std::clamp(analysis.depth, 0, room::kDeepestSearch), {}};
    const core::Position &position = game.node(node).position;
    for (const Variation &variation : analysis.variations) {
        if (std::ssize(evaluation.variations) == room::kMostSharedVariations)
            break;
        room::SharedVariation shared{sharedScore(variation.score), {}};
        for (const core::Move &move : movesOf(position, variation)) {
            if (std::ssize(shared.moves) == room::kLongestSharedVariation)
                break;
            shared.moves.push_back(core::writeUci(move));
        }
        evaluation.variations.push_back(std::move(shared));
    }
    return evaluation;
}

Analysis analysisOf(const room::SharedEvaluation &evaluation)
{
    Analysis analysis;
    analysis.depth = evaluation.depth;
    analysis.selectiveDepth = evaluation.depth;
    for (const room::SharedVariation &variation : evaluation.variations) {
        QStringList moves;
        for (const std::string &move : variation.moves)
            moves.append(QString::fromStdString(move));
        analysis.variations.append({scoreOf(variation.score), moves});
    }
    return analysis;
}
