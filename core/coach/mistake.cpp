// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/mistake.h"

#include "core/coach/consequences.h"
#include "core/coach/drawbacks.h"
#include "core/coach/endgame_king.h"
#include "core/coach/loose_piece.h"
#include "core/coach/plans.h"
#include "core/coach/played_line.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <span>

namespace core {

namespace {

// For comparing two lines, only the last capture of the opponent counts as lost.
constexpr std::size_t kLastExchange = 2;
// If a mate gets this much faster, that is worth a word even in a lost game.
constexpr int kMuchFaster = 2;
// Centipawns between the material and the score
constexpr int kCompensation = 250;
constexpr int kMuch = 300;

// The score of a position counts the moves until mate from there. After the best move there is one less.
Score afterBestMove(const Score &score, Color player)
{
    const Mate *mate = std::get_if<Mate>(&score);
    return mate && mate->winner == player && mate->moves > 0 ? Score(Mate{mate->moves - 1, mate->winner}) : score;
}

const Mate *mateFor(const Score &score, Color winner)
{
    const Mate *mate = std::get_if<Mate>(&score);
    return mate && mate->winner == winner ? mate : nullptr;
}

// Says more than whatever the piece attacks from there.
bool capturesPiece(const Reason &reason)
{
    return reason.motif == Motif::Capture && reason.pieces[1].piece.type != PieceType::Pawn;
}

// Shows why the opponent is happy, although nothing is lost yet.
bool isStrongReply(const Reason &reply)
{
    switch (reply.motif) {
    case Motif::Sacrifice:
    case Motif::DoubleCheck:
    case Motif::DiscoveredCheck:
    case Motif::MateThreat:
    case Motif::KingLosesCastling:
    case Motif::Pin:
    case Motif::AttacksPinnedPiece:
    case Motif::Interference:
    case Motif::DoubleThreat:
    case Motif::SeveralThreats:
    case Motif::NewPassedPawn:
        return true;
    case Motif::Threat:
        return reply.pieces[1].piece.type != PieceType::Pawn;
    case Motif::AdvancedPassedPawn:
        return reply.number <= 2;
    default:
        return capturesPiece(reply);
    }
}

bool isPawnThreat(const Reason &reply)
{
    return reply.motif == Motif::Threat || reply.motif == Motif::CaptureThreat;
}

bool isUsefulReply(const Reason &reply)
{
    switch (reply.motif) {
    case Motif::EscapedAttack:
    case Motif::Protection:
    case Motif::BlockedAttack:
    case Motif::Capture:
    case Motif::AdvancedPassedPawn:
    case Motif::KingsideCastling:
    case Motif::QueensideCastling:
    case Motif::SeventhRank:
    case Motif::OpenFile:
        return true;
    default:
        return false;
    }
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
    case Motif::TradeOffer:
        return true;
    default:
        return motif >= Motif::OfferedPawn;
    }
}

const Reason *reasonWith(const std::vector<Reason> &reasons, Motif motif)
{
    const auto found = std::ranges::find(reasons, motif, &Reason::motif);
    return found == reasons.end() ? nullptr : &*found;
}

// For the comparison of two lines
std::vector<Position> lastExchange(const PlayedLine &line)
{
    const std::vector<Position> &earlier = line.earlier();
    return {earlier.end() - std::min(earlier.size(), kLastExchange), earlier.end()};
}

class MistakeFinder
{
public:
    MistakeFinder(const PlayedLine &line, const Effects &effects, const Evaluation &before, const Evaluation &after,
                  MoveClass moveClass, bool usualStart)
        : line_(line), effects_(effects), before_(before), after_(after), moveClass_(moveClass), usualStart_(usualStart),
          recent_(lastExchange(line)), played_(recent_, line.move(), after.line),
          best_(recent_, before.line.front(), std::span(before.line).subspan(1))
    {
    }

    Mistake find()
    {
        mistake_.drawback = findCause();
        mistake_.better = Alternative{{line_.before(), best_.move()}, best_.continuation(), reasonFor()};
        return mistake_;
    }

private:
    Color player() const { return line_.player(); }
    Color opponent() const { return line_.opponent(); }

    // What has the player overlooked? The most certain damage first: mate, material, a strong reply, and then
    // everything that only shows in comparison with the best move. Sets the punishment or returns a drawback.
    std::optional<Reason> findCause()
    {
        if (punish([](const Reason &reply) { return isDecisive(reply.motif); }) || !isWeak(moveClass_))
            return std::nullopt;
        // If the game is over, the opponent has no reply that could be named.
        const std::vector<Reason> consequences = line_.continuation().empty()
            ? std::vector<Reason>{} : newConsequences(played_, best_, opponent(), after_.score);
        for (const Motif motif : {Motif::LaterGain, Motif::KingHunt}) {
            if (const Reason *found = reasonWith(consequences, motif); found && !isTooLittle(*found)) {
                blame(*found);
                return std::nullopt;
            }
        }
        if (punish(isStrongReply))
            return std::nullopt;
        if (const std::optional<Reason> weakened = findWeakenedKing(line_))
            return weakened;
        const auto other =
            std::ranges::find_if(consequences, [&](const Reason &reason) { return !isTooLittle(reason); });
        if (other != consequences.end()) {
            blame(*other);
            return std::nullopt;
        }
        const bool isCapture = !line_.continuation().empty() && line_.after().pieceAt(line_.continuation().front().to);
        if (!isCapture && punish(isPawnThreat))
            return std::nullopt;
        // These are too small to explain a blunder.
        const bool small = moveClass_ == MoveClass::Inaccuracy || moveClass_ == MoveClass::Mistake;
        for (const std::optional<Reason> &found :
             {findLostCastling(line_), usualStart_ ? findLostTime(line_, best_) : std::nullopt}) {
            if (small && found)
                return found;
        }
        if (punish(isUsefulReply))
            return std::nullopt;
        const bool wasLost = standingOf(before_.score, player()) == Standing::Lost;
        if (const std::optional<Reason> doubled = newDoubledPawns(); small && doubled && !wasLost)
            return doubled;
        punish([&](const Reason &reply) {
            const bool isGoodPlace = reply.motif >= Motif::OfferedPawn && reply.motif < Motif::Plan;
            return moveClass_ == MoveClass::Inaccuracy && isGoodPlace;
        });
        return std::nullopt;
    }

    // The opponent profits after his best reply.
    void blame(const Reason &reason)
    {
        const std::vector<Move> &moves = line_.continuation();
        mistake_.punishment = Alternative{{line_.after(), moves.front()}, {moves.begin() + 1, moves.end()}, reason};
    }

    // Explains the damage with the reply of the opponent, if that does something of this kind.
    template <typename Condition>
    bool punish(Condition counts)
    {
        if (line_.continuation().empty())
            return false;
        const std::vector<Move> &moves = line_.continuation();
        const PlayedLine reply(std::array{line_.before(), line_.after()}, moves.front(), std::span(moves).subspan(1));
        for (const auto &[motif, effect] : effectsOf(reply, {afterBestMove(after_.score, reply.player()), true})) {
            // Taking back is no news, and neither is a capture that comes after the best move as well.
            const bool isExpected = motif == Motif::Capture
                && (reply.isRecapture() || (!best_.continuation().empty() && best_.continuation().front() == reply.move()));
            const bool comesAnyway = isMate(motif) ? !allowsMate(before_.score, after_.score, player()) : wouldHappenAnyway(effect);
            if (!counts(effect) || isExpected || comesAnyway || isTooLittle(effect))
                continue;
            blame(effect);
            return true;
        }
        return false;
    }

    // Not the fault of this move.
    bool wouldHappenAnyway(const Reason &effect) const
    {
        return effect.material.worth > 0 && effect.material.worth <= worthWonIn(best_, effect.player);
    }

    // If only pawns fall but much more is lost, something else has gone wrong. In an endgame, a pawn may decide.
    bool isTooLittle(const Reason &reason) const
    {
        const bool isPlainGain = reason.motif == Motif::CapturedLoosePiece || reason.motif == Motif::MaterialGain
            || reason.motif == Motif::LaterGain;
        const MaterialGain &gain = reason.material;
        const Centipawns *before = std::get_if<Centipawns>(&before_.score);
        const Centipawns *after = std::get_if<Centipawns>(&after_.score);
        if (!isPlainGain || gain.worth == 0 || gain.worth != gain.pawns || !before || !after || isEndgame(line_.before()))
            return false;
        return std::abs(before->value - after->value) > std::max(kMuch, 200 * gain.worth);
    }

    // Whoever stands much worse than his pieces are worth has paid for them, so it would be wrong to say he won them.
    static bool isPlausible(const Reason &gain, const PlayedLine &line, const Score &score)
    {
        const Centipawns *centipawns = std::get_if<Centipawns>(&score);
        if (!centipawns)
            return std::get<Mate>(score).winner == gain.player;
        const int balance = materialBalance(line.before(), gain.player) + gain.material.worth;
        return balance * 100 - (gain.player == Color::White ? centipawns->value : -centipawns->value) <= kCompensation;
    }

    // What the side gets out of one line, but not out of the other. score: of the first line
    std::vector<Reason> newConsequences(const PlayedLine &line, const PlayedLine &other, Color side,
                                        const Score &score) const
    {
        std::vector<Reason> consequences = consequencesOf(line, side);
        const std::vector<Reason> known = consequencesOf(other, side);
        std::erase_if(consequences, [&](const Reason &reason) {
            // The other line does the same at once.
            if (reason.motif == Motif::LaterThreat && other.moved() == reason.pieces.front())
                return true;
            if (reason.motif == Motif::LaterGain) {
                const bool atOnce = reason.move->move == line.move() && reason.move->position.repeats(line.before());
                return reason.material.worth <= worthWonIn(other, side) || !isPlausible(reason, line, score)
                    || (atOnce && hasCaptured(reason.material.worth));
            }
            return reasonWith(known, reason.motif) != nullptr;
        });
        return consequences;
    }

    std::optional<Reason> newDoubledPawns() const
    {
        return findDoubledPawns(best_) ? std::nullopt : findDoubledPawns(line_);
    }

    // Does the capture that the opponent punishes this move with no longer work after the best one?
    std::optional<Reason> findPreventedCapture() const
    {
        if (!mistake_.punishment || !isDecisive(mistake_.punishment->reason.motif))
            return std::nullopt;
        const MoveInPosition &reply = mistake_.punishment->first;
        const std::optional<Piece> target = reply.position.pieceAt(reply.move.to);
        if (!target || reply.move.to == line_.move().to || line_.before().pieceAt(reply.move.to) != target
            || best_.move().from == reply.move.to
            || best_.after().pieceAt(reply.move.from) != reply.position.pieceAt(reply.move.from)
            || isLoose(best_.after(), reply.move.to) || best_.after().inCheck()) // A check only delays the capture.
            return std::nullopt;
        return Reason{.motif = Motif::PreventsCapture, .player = player(), .move = reply};
    }

    Reason reasonFor() const
    {
        const Effects effects = effectsOf(best_, {afterBestMove(before_.score, player()), true});
        for (const auto &[motif, effect] : effects) {
            if (isDecisive(motif) && isNew(effect))
                return effect;
        }
        const std::vector<Reason> consequences = newConsequences(best_, played_, player(), before_.score);
        if (const Reason *gain = reasonWith(consequences, Motif::LaterGain))
            return *gain;
        if (const std::optional<Reason> prevented = findPreventedCapture())
            return *prevented;
        if (const Reason *hunt = reasonWith(consequences, Motif::KingHunt))
            return *hunt;
        for (const auto &[motif, effect] : effects) {
            // That the best move captures or gives check says less than what follows.
            if (!isDecisive(motif) && motif < Motif::Plan && (!leavesQuestions(motif) || capturesPiece(effect))
                && motif != Motif::TakenSquare && motif != Motif::CoversPiece && isNew(effect))
                return effect;
        }
        if (!consequences.empty())
            return consequences.front();
        if (const std::optional<Reason> plan = findPlan(best_))
            return *plan;
        return {.motif = Motif::PlainMove, .player = player(), .pieces = {best_.moved()},
                .after = standingOf(before_.score, player())};
    }

    // Whoever has just captured a rook does not want to hear that he could have won one.
    bool hasCaptured(int worth) const
    {
        return line_.captured() && gainOf(line_.captured()->piece.type).worth >= worth;
    }

    // Does the played move not do the same?
    bool isNew(const Reason &effect) const
    {
        if (effect.material.worth > 0)
            return !hasCaptured(effect.material.worth)
                && worthWonIn(played_, player()) < std::max(worthWonIn(best_, player()), best_.gain().worth);
        const auto [first, last] = effects_.equal_range(effect.motif);
        if (effect.motif == Motif::ForcedMate)
            return first == last || first->second.number > effect.number;
        return std::none_of(first, last, [&](const auto &played) {
            return isCommon(effect.motif) || played.second.pieces == effect.pieces;
        });
    }

    const PlayedLine &line_;
    const Effects &effects_;
    const Evaluation &before_;
    const Evaluation &after_;
    MoveClass moveClass_;
    bool usualStart_;
    std::vector<Position> recent_;
    PlayedLine played_; // the same as line_, only for the comparison with the best move
    PlayedLine best_;
    Mistake mistake_{{}, {}, {{line_.before(), best_.move()}, {}, {.motif = Motif::PlainMove, .player = player()}}};
};

} // namespace

bool isWeak(MoveClass moveClass)
{
    return moveClass >= MoveClass::Inaccuracy;
}

bool allowsMate(const Score &before, const Score &after, Color player)
{
    const Color opponent = player == Color::White ? Color::Black : Color::White;
    const Mate *earlier = mateFor(before, opponent);
    return isShortMate(after, opponent) && (!earlier || earlier->moves >= std::get<Mate>(after).moves + kMuchFaster);
}

bool missesMate(const Score &before, const Score &after, Color player)
{
    if (!isShortMate(before, player))
        return false;
    const int earlier = std::get<Mate>(before).moves;
    const Mate *now = mateFor(after, player);
    return !now || (now->moves > 0 && (earlier == 1 || now->moves > earlier));
}

Mistake findMistake(const PlayedLine &line, const Effects &effects, const Evaluation &before, const Evaluation &after,
                    MoveClass moveClass, bool usualStart)
{
    return MistakeFinder(line, effects, before, after, moveClass, usualStart).find();
}

} // namespace core
