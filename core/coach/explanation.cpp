// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/explanation.h"

#include "core/coach/drawbacks.h"
#include "core/coach/effects.h"
#include "core/coach/played_line.h"

#include <algorithm>
#include <span>

namespace core {

namespace {

constexpr std::size_t kMaxReasons = 2;
constexpr int kShortMate = 5;
// Enough to notice that a capture only takes back what was lost shortly before.
constexpr std::size_t kEarlierPositions = 5;

std::vector<Position> positionsBefore(const Game &game, std::size_t ply)
{
    std::vector<Position> positions;
    for (std::size_t index = ply - std::min(ply, kEarlierPositions); index < ply; ++index)
        positions.push_back(game.node(game.mainLine()[index]).position);
    return positions;
}

// The score of a position counts the moves until mate from there. After the best move there is one less.
Score afterBestMove(const Score &score, Color player)
{
    const Mate *mate = std::get_if<Mate>(&score);
    return mate && mate->winner == player && mate->moves > 0 ? Score(Mate{mate->moves - 1, mate->winner}) : score;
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

bool isMateFor(const Score &score, Color winner)
{
    const Mate *mate = std::get_if<Mate>(&score);
    return mate && mate->winner == winner;
}

bool isDecisiveReply(const Reason &reply)
{
    return isDecisive(reply.motif);
}

// Shows better than the score alone why the opponent is happy, although nothing is lost yet.
bool isStrongReply(const Reason &reply)
{
    switch (reply.motif) {
    case Motif::Sacrifice:
    case Motif::DoubleCheck:
    case Motif::DiscoveredCheck:
    case Motif::MateThreat:
    case Motif::KingLosesCastling:
    case Motif::Pin:
    case Motif::Interference:
    case Motif::DoubleThreat:
    case Motif::SeveralThreats:
    case Motif::NewPassedPawn:
        return true;
    case Motif::Threat:
        return reply.pieces[1].piece.type == PieceType::Queen || reply.pieces[1].piece.type == PieceType::Rook;
    default:
        return false;
    }
}

bool isUsefulReply(const Reason &reply)
{
    return reply.motif == Motif::Threat || reply.motif == Motif::EscapedAttack;
}

// If both moves do that, it does not explain the difference, no matter with which pieces.
bool isCommon(Motif motif)
{
    switch (motif) {
    case Motif::CheckCapturesAttacker:
    case Motif::CheckBlocked:
    case Motif::CheckEvaded:
    case Motif::EscapedAttack:
    case Motif::Recapture:
    case Motif::SimplifyingTrade:
    case Motif::Trade:
        return true;
    default:
        return motif >= Motif::Development;
    }
}

class Explainer
{
public:
    Explainer(const Game &game, std::size_t ply, const Evaluation &before, const Evaluation &after, MoveClass moveClass)
        : before_(before), after_(after), earlier_(positionsBefore(game, ply)),
          line_(earlier_, *game.node(game.mainLine()[ply]).move, after.line), weak_(isWeak(moveClass)),
          usualStart_(game.node(Game::kStart).position.repeats(Position())),
          explanation_{moveClass, {line_.before(), line_.move()}, std::nullopt, {}, std::nullopt, std::nullopt}
    {
        effects_ = effectsOf(line_, {after.score, !weak_});
        if (const std::optional<Motif> draw = drawAt(game, ply))
            effects_.emplace(*draw, Reason{.motif = *draw, .player = player()});
        if (moveClass == MoveClass::Theory)
            explanation_.opening = findOpening(line_.after());
    }

    MoveExplanation explain()
    {
        // Two searches may disagree. Then the engine's own choice allows or misses a mate, and nothing was better.
        const bool hasBetter = !before_.line.empty() && before_.line.front() != line_.move();
        if (weak_ || (hasBetter && (allowsMate() || missesMate())))
            explainWeakMove();
        else
            explainGoodMove();
        return std::move(explanation_);
    }

private:
    Color player() const { return line_.player(); }

    bool allowsMate() const
    {
        return isMateFor(after_.score, line_.opponent()) && !isMateFor(before_.score, line_.opponent());
    }

    // Only short ones. In a won position, missing a long one is no reason to criticize a good move.
    bool missesMate() const
    {
        const Mate *mate = std::get_if<Mate>(&before_.score);
        return mate && mate->winner == player() && mate->moves <= kShortMate && !isMateFor(after_.score, player());
    }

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
        // Being theory is a reason of its own.
        const std::size_t limit = explanation_.moveClass == MoveClass::Theory ? kMaxReasons - 1 : kMaxReasons;
        for (const auto &[motif, effect] : effects_) {
            if (reasons.size() == limit)
                break;
            if (!reasons.empty() && saysLittle(motif))
                continue;
            if (std::ranges::none_of(reasons, [&](const Reason &reason) { return overlap(reason, effect); }))
                reasons.push_back(effect);
            if (endsGame(motif))
                break;
        }
    }

    // Also for moves of better classes that allow or miss a mate: once a game is decided, that costs hardly any
    // points.
    void explainWeakMove()
    {
        const PlayedLine best(earlier_, before_.line.front(), std::span(before_.line).subspan(1));
        std::vector<Reason> drawbacks;
        if (!punish(best, isDecisiveReply) && weak_)
            findDrawback(best, drawbacks);

        std::vector<Reason> &reasons = explanation_.reasons;
        const bool saysMuch = effects_.begin()->first < Motif::MoreActivity;
        if (saysMuch || (!explanation_.punishment && drawbacks.empty()))
            reasons.push_back(effects_.begin()->second);
        reasons.insert(reasons.end(), drawbacks.begin(), drawbacks.end());
        explanation_.better = Alternative{{line_.before(), best.move()}, best.continuation(), reasonFor(best)};
    }

    // Explains the damage with the reply of the opponent, if that does something of this kind.
    template <typename Condition>
    bool punish(const PlayedLine &best, Condition counts)
    {
        if (line_.continuation().empty())
            return false;
        std::vector<Position> earlier(earlier_);
        earlier.push_back(line_.after());
        if (earlier.size() > kEarlierPositions)
            earlier.erase(earlier.begin());
        const PlayedLine reply(earlier, line_.continuation().front(), std::span(line_.continuation()).subspan(1));
        for (const auto &[motif, effect] : effectsOf(reply, {afterBestMove(after_.score, reply.player()), true})) {
            if (!counts(effect) || wouldHappenAnyway(effect, best))
                continue;
            explanation_.punishment = Alternative{{line_.after(), reply.move()}, reply.continuation(), effect};
            return true;
        }
        return false;
    }

    // Not the fault of this move.
    bool wouldHappenAnyway(const Reason &effect, const PlayedLine &best) const
    {
        return effect.material.pawns > 0
            && effect.material.pawns <= gainAlong(best.positions(), earlier_, effect.player).gain.pawns;
    }

    void findDrawback(const PlayedLine &best, std::vector<Reason> &drawbacks)
    {
        std::optional<Reason> found = findWeakenedKing(line_);
        // These are too small to explain a blunder.
        const bool small = explanation_.moveClass == MoveClass::Inaccuracy || explanation_.moveClass == MoveClass::Mistake;
        if (!found && small)
            found = findLostCastling(line_);
        if (!found && small && usualStart_)
            found = findLostTime(line_, best);
        if (found) {
            drawbacks.push_back(*found);
            return;
        }
        if (punish(best, isStrongReply))
            return;
        const Standing before = standingOf(before_.score, player());
        const Standing after = standingOf(after_.score, player());
        if (before != after || !punish(best, isUsefulReply))
            drawbacks.push_back({.motif = Motif::WorseStanding, .player = player(), .before = before, .after = after});
    }

    Reason reasonFor(const PlayedLine &best) const
    {
        const bool changesStanding = standingOf(before_.score, player()) != standingOf(after_.score, player());
        for (const auto &[motif, effect] : effectsOf(best, {afterBestMove(before_.score, player()), true})) {
            const bool winsMaterial = isDecisive(motif) && effect.material.pawns > 0;
            if (winsMaterial && line_.gain().pawns >= best.gain().pawns)
                continue;
            const auto [first, last] = effects_.equal_range(motif);
            const bool same = std::any_of(first, last, [&](const auto &played) {
                return isCommon(motif) || played.second.pieces == effect.pieces;
            });
            // That the best move captures or gives check says less than what it is worth.
            const bool obvious = changesStanding && (motif == Motif::Capture || motif == Motif::Check);
            if ((same && !winsMaterial) || obvious || saysLittle(motif))
                continue;
            return effect;
        }
        return {.motif = Motif::PlainMove, .player = player(), .pieces = {best.moved()},
                .before = standingOf(after_.score, player()), .after = standingOf(before_.score, player())};
    }

    const Evaluation &before_;
    const Evaluation &after_;
    std::vector<Position> earlier_;
    PlayedLine line_;
    bool weak_;
    bool usualStart_;
    Effects effects_;
    MoveExplanation explanation_;
};

} // namespace

bool isWeak(MoveClass moveClass)
{
    return moveClass >= MoveClass::Inaccuracy;
}

std::optional<MoveExplanation> explainMove(const Game &game, std::size_t ply, Evaluations evaluations)
{
    const std::optional<MoveReview> review = reviewMove(game, ply, evaluations);
    if (!review || (isWeak(review->moveClass) && evaluations[ply - 1]->line.empty()))
        return std::nullopt;
    return Explainer(game, ply, *evaluations[ply - 1], *evaluations[ply], review->moveClass).explain();
}

} // namespace core
