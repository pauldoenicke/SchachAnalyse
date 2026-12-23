// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/board_hints.h"

namespace {

using core::Motif;

struct Relation
{
    std::size_t from; // index in Reason::pieces
    std::size_t to;
};

std::vector<Relation> relationsIn(const core::Reason &reason)
{
    switch (reason.motif) {
    case Motif::Checkmate:
    case Motif::BackRankMate:
    case Motif::Check:
    case Motif::Threat:
    case Motif::Protection:
    case Motif::TradeOffer:
    case Motif::AttacksPinnedPiece:
    case Motif::CoversPiece:
    case Motif::PawnLever:
        return {{0, 1}};
    case Motif::Fork:
    case Motif::Skewer:
    case Motif::Pin:
    case Motif::DoubleThreat:
        return {{0, 1}, {0, 2}};
    case Motif::DiscoveredAttack:
    case Motif::DiscoveredCheck:
        return {{1, 2}};
    case Motif::DoubleCheck:
        return {{0, 2}, {1, 2}};
    default:
        return {};
    }
}

CoachArrow arrowOf(const core::Move &move, CoachArrow::Kind kind)
{
    return {.from = move.from.index, .to = move.to.index, .kind = kind};
}

} // namespace

QList<int> squaresFor(const core::MoveExplanation &explanation)
{
    QList<int> squares;
    const auto add = [&](core::Square square) {
        if (!squares.contains(square.index))
            squares.append(square.index);
    };
    const std::optional<core::Position> shown = explanation.played.position.after(explanation.played.move);
    for (const core::Reason &reason : explanation.reasons) {
        for (const core::PlacedPiece &placed : reason.pieces) {
            if (shown->pieceAt(placed.square) == placed.piece)
                add(placed.square);
        }
        if (reason.square)
            add(*reason.square);
    }
    return squares;
}

QList<CoachArrow> arrowsFor(const core::MoveExplanation &explanation)
{
    QList<CoachArrow> arrows;
    for (const core::Reason &reason : explanation.reasons) {
        for (const Relation relation : relationsIn(reason)) {
            arrows.append(arrowOf({reason.pieces[relation.from].square, reason.pieces[relation.to].square}, CoachArrow::Effect));
        }
    }
    if (explanation.punishment)
        arrows.append(arrowOf(explanation.punishment->first.move, CoachArrow::Reply));
    if (explanation.better)
        arrows.append(arrowOf(explanation.better->first.move, CoachArrow::Better));
    return arrows;
}
