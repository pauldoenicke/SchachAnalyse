// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/game_review.h"

#include <algorithm>
#include <charconv>
#include <vector>

namespace core {

namespace {

std::optional<int> ratingOf(const Game &game, Color color)
{
    const std::string_view text = game.header(color == Color::White ? "WhiteElo" : "BlackElo");
    int rating = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), rating);
    if (result.ec != std::errc() || rating <= 0)
        return std::nullopt;
    return rating;
}

} // namespace

std::optional<Evaluation> evaluationAtEnd(const Game &game, Game::NodeId id)
{
    const Ending ending = game.endingAt(id);
    if (ending == Ending::None)
        return std::nullopt;
    if (ending != Ending::Checkmate)
        return Evaluation{Centipawns{0}, {}, {}};
    const bool whiteIsMated = game.node(id).position.sideToMove() == Color::White;
    return Evaluation{Mate{0, whiteIsMated ? Color::Black : Color::White}, {}, {}};
}

std::optional<MoveReview> reviewMove(const Game &game, std::size_t ply, Evaluations evaluations)
{
    const std::vector<Game::NodeId> &line = game.mainLine();
    const auto known = [&](std::size_t index) { return index < evaluations.size() && evaluations[index].has_value(); };
    if (ply == 0 || ply >= line.size() || !known(ply - 1) || !known(ply) || (ply > 1 && !known(ply - 2))
        || !game.isFinished())
        return std::nullopt;

    const Game::Node &node = game.node(line[ply]);
    const Game::Node &before = game.node(line[ply - 1]);
    const Color player = before.position.sideToMove();
    PlayedMove played{before.position, *node.move, *evaluations[ply - 1], *evaluations[ply]};
    played.rating = ratingOf(game, player);
    played.theory = isTheory(node.position);
    if (ply > 1) {
        const Position &earlier = game.node(line[ply - 2]).position;
        played.previous = PlayedMove::Previous{earlier, *before.move, evaluations[ply - 2]->score};
    }

    const auto chances = [&](const Score &score) {
        return player == Color::White ? winPercent(score) : 100 - winPercent(score);
    };
    return MoveReview{classify(played), expectedPointsLost(played),
                      moveAccuracy(chances(played.before.score), chances(played.after.score))};
}

bool isComplete(Evaluations evaluations)
{
    // Not &std::optional<Evaluation>::has_value, which not every standard library accepts here.
    return std::ranges::all_of(evaluations, [](const std::optional<Evaluation> &evaluation) { return evaluation.has_value(); });
}

GameAccuracy reviewAccuracy(const Game &game, Evaluations evaluations)
{
    if (evaluations.size() != game.mainLine().size() || !isComplete(evaluations) || !game.isFinished())
        return {};
    std::vector<double> chances;
    chances.reserve(evaluations.size());
    for (const std::optional<Evaluation> &evaluation : evaluations)
        chances.push_back(winPercent(evaluation->score));
    return gameAccuracy(chances, game.node(Game::kStart).position.sideToMove());
}

std::optional<Opening> openingAt(const Game &game, Game::NodeId id)
{
    std::optional<Opening> opening = findOpening(game.node(id).position);
    while (!opening && id != Game::kStart) {
        id = game.node(id).parent;
        opening = findOpening(game.node(id).position);
    }
    return opening;
}

} // namespace core
