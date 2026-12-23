// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/evaluation/move_class.h"

#include "core/evaluation/expected_points.h"
#include "core/evaluation/sacrifice.h"

#include <algorithm>

namespace core {

namespace {

// Greatest loss for each class, published by Chess.com.
constexpr double kExcellent = 0.02;
constexpr double kGood = 0.05;
constexpr double kInaccuracy = 0.10;
constexpr double kMistake = 0.20;

// Own values for terms that Chess.com does not define in numbers, as expected points.
constexpr double kNotBad = 0.45;
constexpr double kWinning = 0.70;
constexpr double kCompletelyWinning = 0.90;
// Applies as well, because weak players only reach 0.90 at eleven pawns. Without a rating, both are the same.
constexpr int kCompletelyWinningCentipawns = 600;

bool isCapture(const Position &position, const Move &move)
{
    // A pawn only changes its file when capturing, so an empty target square means en passant.
    return position.pieceAt(move.to)
        || (position.pieceAt(move.from)->type == PieceType::Pawn && move.from.file() != move.to.file());
}

class Judge
{
public:
    explicit Judge(const PlayedMove &played)
        : played_(played), player_(played.position.sideToMove()), before_(points(played.before.score)),
          after_(points(played.after.score))
    {
    }

    double loss() const { return isBest() ? 0 : std::max(0.0, before_ - after_); }

    MoveClass result() const
    {
        // Obvious, even if everything else would lose.
        if (mates())
            return MoveClass::Best;
        const double lost = loss();
        // The opening list also contains traps and the blunders that lead into them.
        if (played_.theory && lost <= kMistake)
            return MoveClass::Theory;
        if (lost <= kExcellent && isBrilliant())
            return MoveClass::Brilliant;
        if (isEngineMove() && isGreat())
            return MoveClass::Great;
        if (isBest())
            return MoveClass::Best;
        if (lost > kInaccuracy && isMiss())
            return MoveClass::Miss;
        return lost <= kExcellent ? MoveClass::Excellent
            : lost <= kGood       ? MoveClass::Good
            : lost <= kInaccuracy ? MoveClass::Inaccuracy
            : lost <= kMistake    ? MoveClass::Mistake
                                  : MoveClass::Blunder;
    }

private:
    double points(const Score &score) const { return expectedPoints(score, player_, played_.rating); }

    bool isEngineMove() const
    {
        return !played_.before.line.empty() && played_.before.line.front() == played_.move;
    }

    bool mates() const
    {
        const Mate *mate = std::get_if<Mate>(&played_.after.score);
        return mate && mate->moves == 0 && mate->winner == player_;
    }

    // Two searches never agree exactly, so an equal score of another move does not make it the best one.
    // Mates are exact: every move that keeps the shortest one is as good as the engine's.
    bool isBest() const
    {
        if (isEngineMove() || mates())
            return true;
        const Mate *before = std::get_if<Mate>(&played_.before.score);
        const Mate *after = std::get_if<Mate>(&played_.after.score);
        return before && after && before->winner == player_ && after->winner == player_
            && after->moves < before->moves;
    }

    // Score of the best move other than the played one.
    std::optional<Score> withoutMove() const
    {
        return isEngineMove() ? played_.before.alternative : std::optional(played_.before.score);
    }

    bool isCompletelyWinning(const Score &score) const
    {
        const Centipawns *centipawns = std::get_if<Centipawns>(&score);
        const int advantage = !centipawns ? 0 : player_ == Color::White ? centipawns->value : -centipawns->value;
        return points(score) >= kCompletelyWinning || advantage >= kCompletelyWinningCentipawns;
    }

    bool isBrilliant() const
    {
        const std::optional<Score> other = withoutMove();
        if (!other || isCompletelyWinning(*other) || after_ < kNotBad || !offersPiece(played_.position, played_.move))
            return false;
        const Mate *mate = std::get_if<Mate>(&played_.after.score);
        return (mate && mate->winner == player_) || !regainsMaterial(played_.position, played_.move, played_.after.line);
    }

    bool isGreat() const
    {
        const std::optional<Score> other = withoutMove();
        return other && before_ - points(*other) > kInaccuracy && !isCompletelyWinning(*other) && before_ >= kNotBad
            && !isObvious();
    }

    // Taking back, taking what hangs or playing the only legal move needs no special insight.
    bool isObvious() const
    {
        if (played_.position.legalMoves().size() == 1)
            return true;
        if (!isCapture(played_.position, played_.move))
            return false;
        const bool takesBack = played_.previous && played_.previous->move.to == played_.move.to
            && isCapture(played_.previous->position, played_.previous->move);
        return takesBack || materialGain(played_.position, played_.move) > 0;
    }

    // The opponent went wrong, and the move only gives that present back. If it does more damage, the normal
    // classes apply.
    bool isMiss() const
    {
        if (!played_.previous)
            return false;
        const double original = points(played_.previous->score);
        return before_ - original > kInaccuracy && before_ >= kWinning && after_ < kWinning
            && original - after_ <= kInaccuracy;
    }

    const PlayedMove &played_;
    Color player_;
    double before_;
    double after_;
};

} // namespace

double expectedPointsLost(const PlayedMove &played)
{
    return Judge(played).loss();
}

MoveClass classify(const PlayedMove &played)
{
    return Judge(played).result();
}

} // namespace core
