// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/explanation.h"

#include "core/coach/effects.h"
#include "core/coach/mistake.h"
#include "core/coach/plans.h"
#include "core/coach/played_line.h"

#include <algorithm>
#include <array>
#include <span>

namespace core {

namespace {

constexpr std::size_t kMaxReasons = 2;
// Enough to notice that a capture only takes back what was lost shortly before.
constexpr std::size_t kEarlierPositions = 5;
constexpr int kDecided = 2000;

std::vector<Position> positionsBefore(const Game &game, std::size_t ply)
{
    std::vector<Position> positions;
    for (std::size_t index = ply - std::min(ply, kEarlierPositions); index < ply; ++index)
        positions.push_back(game.node(game.mainLine()[index]).position);
    return positions;
}

// Draws on the board that only the course of the game reveals.
std::optional<Motif> drawAt(const Game &game, std::size_t ply)
{
    const Game::NodeId id = game.mainLine()[ply];
    switch (game.endingAt(id)) {
    case Ending::InsufficientMaterial: return Motif::InsufficientMaterial;
    case Ending::SeventyFiveMoves: return Motif::MovesWithoutProgress;
    case Ending::FivefoldRepetition: return Motif::RepeatedPosition;
    default: break;
    }
    const bool endsHere = ply + 1 == game.mainLine().size() && game.result() == Result::Draw;
    if (endsHere && game.drawClaimsAt(id).threefoldRepetition)
        return Motif::RepeatedPosition;
    return std::nullopt;
}

// What a weak move achieves nevertheless. A good place for a piece is no news then.
bool isWorthMentioning(Motif motif)
{
    return motif <= Motif::TradeOffer && motif != Motif::ReleasedPin;
}

// Whoever is mated next does not want to read about a threat of his own.
bool mattersBeforeMate(Motif motif)
{
    return motif <= Motif::EscapedAttack;
}

class Explainer
{
public:
    Explainer(const Game &game, std::size_t ply, const Evaluation &before, const Evaluation &after, MoveClass moveClass)
        : before_(before), after_(after),
          line_(positionsBefore(game, ply), *game.node(game.mainLine()[ply]).move, after.line),
          usualStart_(game.node(Game::kStart).position.repeats(Position())),
          explanation_{.moveClass = moveClass, .played = {line_.before(), line_.move()}}
    {
        effects_ = effectsOf(line_, {after.score, !isWeak(moveClass)});
        if (const std::optional<Motif> draw = drawAt(game, ply))
            effects_.emplace(*draw, Reason{.motif = *draw, .player = player()});
        if (moveClass == MoveClass::Theory)
            explanation_.opening = findOpening(line_.after());
    }

    MoveExplanation explain()
    {
        // Two searches may disagree. Then the engine's own choice allows or misses a mate, and nothing was better.
        const bool hasBetter = !before_.line.empty() && before_.line.front() != line_.move();
        const Score &before = before_.score;
        const Score &after = after_.score;
        const bool concernsMate = allowsMate(before, after, player()) || missesMate(before, after, player());
        if (isWeak(explanation_.moveClass) || (hasBetter && concernsMate))
            explainWeakMove();
        else
            explainGoodMove();
        return std::move(explanation_);
    }

private:
    Color player() const { return line_.player(); }
    Color opponent() const { return line_.opponent(); }

    void explainGoodMove()
    {
        std::vector<Reason> &reasons = explanation_.reasons;
        if (line_.before().legalMoves().size() == 1)
            effects_.emplace(Motif::OnlyLegalMove, Reason{.motif = Motif::OnlyLegalMove, .player = player()});
        else if (explanation_.moveClass == MoveClass::Great && before_.alternative) {
            effects_.emplace(Motif::OnlyGoodMove, Reason{.motif = Motif::OnlyGoodMove, .player = player(),
                                                         .before = standingOf(*before_.alternative, player()),
                                                         .after = standingOf(after_.score, player())});
        }
        // "Only good move" does not say why, so there is room for one more.
        const std::size_t limit = effects_.contains(Motif::OnlyGoodMove) ? kMaxReasons + 1 : kMaxReasons;
        for (const auto &[motif, effect] : effects_) {
            if (motif >= Motif::Plan && !reasons.empty())
                break;
            // For theory, the opening is enough to say about a quiet move.
            if (explanation_.moveClass == MoveClass::Theory && motif == Motif::PlainMove)
                break;
            if (std::ranges::none_of(reasons, [&](const Reason &reason) { return overlap(reason, effect); }))
                reasons.push_back(effect);
            if (endsGame(motif) || reasons.size() == limit)
                return;
        }
        // Whoever mates in a few moves needs no plan.
        if (reasons.size() != 1 || isShortMate(after_.score, player()))
            return;
        if (reasons.front().motif != Motif::PlainMove && !leavesQuestions(reasons.front().motif))
            return;
        explanation_.next = findNextStep();
        if (explanation_.next || reasons.front().motif == Motif::PlainMove)
            return;
        if (const std::optional<Reason> plan = findPlan(line_))
            reasons.push_back(*plan);
    }

    // The next move that has a point of its own
    std::optional<NextStep> findNextStep() const
    {
        const std::vector<Move> &moves = line_.continuation();
        const std::size_t index = standingOf(after_.score, player()) == Standing::Lost ? 0 : 1;
        if (moves.size() <= index)
            return std::nullopt;
        const std::array earlier{index == 0 ? line_.before() : line_.after(), line_.positions()[index]};
        const PlayedLine step(earlier, moves[index], std::span(moves).subspan(index + 1));
        // How long a mate still takes is of no interest here.
        const Mate *mate = std::get_if<Mate>(&after_.score);
        const Score score = !mate ? after_.score : Centipawns{mate->winner == Color::White ? kDecided : -kDecided};
        // Shortly before the mate, a covered pawn no longer matters.
        const bool isMated = isShortMate(after_.score, opponent());
        for (const auto &[motif, effect] : effectsOf(step, {score, true})) {
            const bool matters = isMated ? isDecisive(motif) || motif == Motif::MateThreat
                                         : motif < Motif::Plan && (!leavesQuestions(motif) || motif == Motif::Capture);
            if (matters) {
                const Alternative next{{line_.positions()[index], step.move()}, step.continuation(), effect};
                return NextStep{index == 0 ? std::nullopt : std::optional(MoveInPosition{line_.after(), moves.front()}), next};
            }
        }
        return std::nullopt;
    }

    // Also for moves of better classes that allow or miss a mate: once a game is decided, that costs hardly any
    // points.
    void explainWeakMove()
    {
        const Mistake mistake = findMistake(line_, effects_, before_, after_, explanation_.moveClass, usualStart_);
        explanation_.punishment = mistake.punishment;
        explanation_.better = mistake.better;

        const auto &[motif, effect] = *effects_.begin();
        const bool isMated = explanation_.punishment && isMate(explanation_.punishment->reason.motif);
        if (isWorthMentioning(motif) && (!isMated || mattersBeforeMate(motif)))
            explanation_.reasons.push_back(effect);
        // A missed mate speaks for itself, and missed material does as long as something else is said about the move.
        const Motif better = mistake.better.reason.motif;
        const bool missesMaterial = isDecisive(better) || better == Motif::LaterGain;
        const bool speaks = isMate(better) || (missesMaterial && !explanation_.reasons.empty());
        if (mistake.drawback)
            explanation_.reasons.push_back(*mistake.drawback);
        else if (!explanation_.punishment && !speaks)
            explanation_.reasons.push_back(worseStanding());
    }

    Reason worseStanding() const
    {
        Reason reason{.motif = Motif::WorseStanding, .player = player(), .before = standingOf(before_.score, player()),
                      .after = standingOf(after_.score, player())};
        if (!line_.continuation().empty())
            reason.move = MoveInPosition{line_.after(), line_.continuation().front()};
        return reason;
    }

    const Evaluation &before_;
    const Evaluation &after_;
    PlayedLine line_;
    bool usualStart_;
    Effects effects_;
    MoveExplanation explanation_;
};

} // namespace

std::optional<MoveExplanation> explainMove(const Game &game, std::size_t ply, Evaluations evaluations)
{
    const std::optional<MoveReview> review = reviewMove(game, ply, evaluations);
    if (!review || (isWeak(review->moveClass) && evaluations[ply - 1]->line.empty()))
        return std::nullopt;
    return Explainer(game, ply, *evaluations[ply - 1], *evaluations[ply], review->moveClass).explain();
}

} // namespace core
