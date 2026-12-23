// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/game_summary.h"

#include "core/coach/explanation.h"

#include <algorithm>
#include <array>

namespace core {

namespace {

using Problem = GameSummary::Problem;

std::optional<Problem> problemOf(const MoveExplanation &explanation)
{
    if (explanation.punishment)
        return explanation.punishment->reason.motif <= Motif::ForcedMate ? Problem::KingInDanger : Problem::LostMaterial;
    for (const Reason &reason : explanation.reasons) {
        if (reason.motif == Motif::WeakenedKing || reason.motif == Motif::LostCastling)
            return Problem::KingInDanger;
        if (reason.motif == Motif::LostTime)
            return Problem::SlowDevelopment;
    }
    const Reason &better = explanation.better->reason;
    if (better.motif <= Motif::ForcedMate)
        return Problem::MissedMate;
    if (better.material.pawns > 0)
        return Problem::MissedMaterial;
    return std::nullopt;
}

class Tally
{
public:
    void add(const MoveExplanation &explanation)
    {
        ++side_.moves;
        if (!isWeak(explanation.moveClass))
            return;
        ++side_.weakMoves;
        if (const std::optional<Problem> problem = problemOf(explanation))
            ++counts_[static_cast<std::size_t>(*problem)];
    }

    GameSummary::Side result() const
    {
        GameSummary::Side side = side_;
        const auto most = std::ranges::max_element(counts_);
        if (*most >= 2 && std::ranges::count(counts_, *most) == 1) {
            side.problem = static_cast<Problem>(most - counts_.begin());
            side.problemCount = *most;
        }
        return side;
    }

private:
    GameSummary::Side side_;
    std::array<int, 5> counts_{};
};

std::optional<GameSummary::KeyMoment> decision(Evaluations evaluations, Color winner)
{
    std::size_t ply = evaluations.size();
    while (ply > 0 && standingOf(evaluations[ply - 1]->score, winner) == Standing::Won)
        --ply;
    // Either not even the last position was won, or the first one already was.
    if (ply == evaluations.size() || ply == 0)
        return std::nullopt;
    return GameSummary::KeyMoment{GameSummary::KeyMoment::Kind::Turn, ply, winner};
}

} // namespace

std::optional<GameSummary> summarize(const Game &game, Evaluations evaluations)
{
    const std::vector<Game::NodeId> &line = game.mainLine();
    if (!game.isFinished() || evaluations.size() != line.size()
        || !std::ranges::all_of(evaluations, &std::optional<Evaluation>::has_value))
        return std::nullopt;

    GameSummary summary;
    const Position &last = game.node(line.back()).position;
    const bool mated = last.ending() == Ending::Checkmate;
    if (game.result() == Result::WhiteWins || (mated && last.sideToMove() == Color::Black))
        summary.keyMoment = decision(evaluations, Color::White);
    else if (game.result() == Result::BlackWins || mated)
        summary.keyMoment = decision(evaluations, Color::Black);

    std::array<Tally, 2> tallies;
    double greatestLoss = 0;
    for (std::size_t ply = 1; ply < line.size(); ++ply) {
        const std::optional<MoveExplanation> explanation = explainMove(game, ply, evaluations);
        if (!explanation)
            return std::nullopt;
        const Color player = explanation->played.position.sideToMove();
        tallies[static_cast<std::size_t>(player)].add(*explanation);

        const bool weak = isWeak(explanation->moveClass);
        if (summary.keyMoment && summary.keyMoment->ply == ply && weak && player != summary.keyMoment->winner)
            summary.keyMoment->kind = GameSummary::KeyMoment::Kind::Mistake;
        const double loss = reviewMove(game, ply, evaluations)->loss;
        if (game.result() == Result::Draw && weak && loss > greatestLoss
            && standingOf(evaluations[ply - 1]->score, player) == Standing::Won
            && standingOf(evaluations[ply]->score, player) != Standing::Won) {
            greatestLoss = loss;
            summary.keyMoment = {GameSummary::KeyMoment::Kind::MissedWin, ply, player};
        }
    }
    summary.white = tallies[0].result();
    summary.black = tallies[1].result();
    return summary;
}

} // namespace core
