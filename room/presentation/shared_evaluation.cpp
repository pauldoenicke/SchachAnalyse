// SPDX-License-Identifier: GPL-3.0-or-later
#include "room/presentation/shared_evaluation.h"

#include "core/notation/uci.h"
#include "room/presentation/shared_view.h"

#include <algorithm>

namespace room {

namespace {

bool fits(const SharedScore &score)
{
    if (score.isMate)
        return score.value >= 0 && score.value <= kLongestMate;
    return !score.whiteMates && score.value >= -kHighestCentipawns && score.value <= kHighestCentipawns;
}

bool fits(core::Position position, const SharedVariation &variation)
{
    if (!fits(variation.score) || std::ssize(variation.moves) > kLongestSharedVariation)
        return false;
    for (const std::string &text : variation.moves) {
        const std::optional<core::Move> move = core::readUci(position, text);
        if (!move)
            return false;
        position = *position.after(*move);
    }
    return true;
}

} // namespace

bool fits(const core::Game &game, const SharedEvaluation &evaluation)
{
    if ((evaluation.forGame && !evaluation.line.empty()) || evaluation.depth < 0 || evaluation.depth > kDeepestSearch
        || evaluation.variations.empty() || std::ssize(evaluation.variations) > kMostSharedVariations)
        return false;
    const std::optional<core::Position> position = sharedPosition(game, evaluation.ply, evaluation.line);
    return position && std::ranges::all_of(evaluation.variations, [&](const SharedVariation &variation) {
               return fits(*position, variation);
           });
}

} // namespace room
