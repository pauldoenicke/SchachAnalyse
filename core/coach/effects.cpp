// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/effects.h"

#include "core/coach/activity.h"
#include "core/coach/exchanges.h"
#include "core/coach/king_play.h"
#include "core/coach/pawns.h"
#include "core/coach/tactics.h"
#include "core/coach/threats.h"
#include "core/evaluation/sacrifice.h"

#include <array>

namespace core {

namespace {

std::optional<Reason> findStalemate(const PlayedLine &line)
{
    if (line.after().ending() != Ending::Stalemate)
        return std::nullopt;
    return Reason{.motif = Motif::Stalemate, .player = line.player(),
                  .pieces = {{{line.opponent(), PieceType::King}, line.after().kingSquare(line.opponent())}}};
}

std::optional<Reason> findForcedMate(const PlayedLine &line, const Outlook &outlook)
{
    const Mate *mate = std::get_if<Mate>(&outlook.score);
    if (!mate || mate->moves == 0 || mate->winner != line.player())
        return std::nullopt;
    return Reason{.motif = Motif::ForcedMate, .player = line.player(), .number = mate->moves};
}

std::optional<Reason> findSacrifice(const PlayedLine &line, const Outlook &outlook)
{
    const Standing after = standingOf(outlook.score, line.player());
    if (!outlook.sound || after < Standing::Equal || !offersPiece(line.before(), line.move()))
        return std::nullopt;
    const Mate *mate = std::get_if<Mate>(&outlook.score);
    if (!mate && regainsMaterial(line.before(), line.move(), line.continuation()))
        return std::nullopt;

    std::optional<PlacedPiece> offered;
    int most = 0;
    for (const Move &reply : line.after().legalMoves()) {
        const std::optional<Piece> piece = line.after().pieceAt(reply.to);
        const int gain = piece && piece->type != PieceType::Pawn ? materialGain(line.after(), reply) : 0;
        if (gain > most) {
            most = gain;
            offered = PlacedPiece{*piece, reply.to};
        }
    }
    if (!offered)
        return std::nullopt;
    return Reason{.motif = Motif::Sacrifice, .player = line.player(), .pieces = {*offered}, .after = after,
                  .number = mate ? mate->moves : 0};
}

std::optional<Reason> findMaterialGain(const PlayedLine &line)
{
    // Later gains hardly have to do with this move.
    if (!line.gainsFrom(line.captured() ? 0 : 2))
        return std::nullopt;
    MaterialGain gain = line.gain();
    if (line.captured()) {
        gain = line.gainByCapture();
    } else {
        const int alreadyThere = winnableMaterial(line.before());
        const bool threatens = !line.nextThreat() || winnableMaterial(*line.nextThreat()) > alreadyThere;
        // The answer to a check is forced, so the gain comes from an earlier move.
        if (line.before().inCheck() || !threatens || gain.pawns <= alreadyThere)
            return std::nullopt;
    }
    // Too little to give it a name
    if (gain.amount == MaterialGain::Amount::Other && gain.pawns < 2)
        return std::nullopt;
    return Reason{.motif = Motif::MaterialGain, .player = line.player(), .material = gain};
}

std::optional<Reason> findSingleReply(const PlayedLine &line)
{
    const std::vector<Move> replies = line.after().legalMoves();
    if (replies.size() != 1)
        return std::nullopt;
    return Reason{.motif = Motif::SingleReply, .player = line.player(), .move = MoveInPosition{line.after(), replies.front()}};
}

bool winsMaterial(Motif motif)
{
    return (motif >= Motif::Fork && motif <= Motif::CapturedLoosePiece) || motif == Motif::MaterialGain;
}

// Motifs with the same topic do not go together, 0 goes with everything.
int topicOf(Motif motif)
{
    switch (motif) {
    case Motif::Sacrifice:
    case Motif::Fork:
    case Motif::DiscoveredAttack:
    case Motif::Skewer:
    case Motif::RemovedDefender:
    case Motif::OverloadedDefender:
    case Motif::CapturedLoosePiece:
    case Motif::MaterialGain:
    case Motif::Recapture:
    case Motif::Trade:
    case Motif::SimplifyingTrade:
    case Motif::Capture:
        return 1;
    case Motif::DoubleCheck:
    case Motif::DiscoveredCheck:
    case Motif::KingLosesCastling:
    case Motif::Check:
    case Motif::SingleReply:
        return 2;
    case Motif::CheckEvaded:
    case Motif::CheckBlocked:
    case Motif::CheckCapturesAttacker:
    case Motif::OnlyLegalMove:
        return 3;
    case Motif::NewPassedPawn:
    case Motif::AdvancedPassedPawn:
    case Motif::CenterPawn:
    case Motif::CenterControl:
    case Motif::WingPawn:
    case Motif::TakenSquare:
    case Motif::EscapeSquare:
        return 4;
    case Motif::Development:
    case Motif::SeventhRank:
    case Motif::OpenFile:
    case Motif::HalfOpenFile:
    case Motif::RookBehindPawn:
    case Motif::MoreActivity:
        return 5;
    case Motif::ActiveKing:
    case Motif::KingSupportsPawn:
        return 6;
    default:
        return 0;
    }
}

} // namespace

Effects effectsOf(const PlayedLine &line, const Outlook &outlook)
{
    // Whatever a lost side still captures does not win anything.
    const bool isLost = standingOf(outlook.score, line.player()) == Standing::Lost;
    Effects effects;
    for (const std::optional<Reason> &found : std::array{
             findMate(line), findStalemate(line), findForcedMate(line, outlook), findSacrifice(line, outlook),
             findPromotion(line), findFork(line), findDiscoveredAttack(line), findSkewer(line),
             findRemovedDefender(line), findOverloadedDefender(line), findCapturedLoosePiece(line),
             findMaterialGain(line), findAvertedMate(line), findMateThreat(line), findKingLosesCastling(line),
             findCheck(line), findCheckAnswer(line), findCastling(line), findRecapture(line), findPin(line),
             findThreat(line), findInterference(line), findEscapedAttack(line), findProtection(line), findBlockedAttack(line),
             findTrade(line, standingOf(outlook.score, line.player())), findPassedPawn(line), findDevelopment(line),
             findCenterPawn(line), findCenterControl(line), findWingPawn(line), findOpenedLines(line), findKingSupportsPawn(line), findActiveKing(line),
             findRookPlace(line), findConnectedRooks(line), findTakenSquare(line), findEscapeSquare(line), findQueenTradeOffer(line),
             findSingleReply(line), findCapture(line), findPressure(line), findSupport(line), findMoreActivity(line)}) {
        if (found && !(isLost && winsMaterial(found->motif)))
            effects.emplace(found->motif, *found);
    }
    // The opponent decides whether to take, so there is no certain gain.
    if (effects.contains(Motif::Sacrifice))
        effects.erase(Motif::MaterialGain);
    effects.emplace(Motif::PlainMove,
                    Reason{.motif = Motif::PlainMove, .player = line.player(), .pieces = {line.moved()},
                           .after = standingOf(outlook.score, line.player())});
    return effects;
}

bool overlap(const Reason &first, const Reason &second)
{
    if (first.motif == second.motif)
        return true;
    const auto captures = [](Motif motif) {
        return motif == Motif::Promotion || motif == Motif::CheckCapturesAttacker || motif == Motif::Recapture
            || motif == Motif::Trade
            || motif == Motif::SimplifyingTrade || motif == Motif::Capture;
    };
    if (captures(first.motif) && captures(second.motif))
        return true;
    // An attack that wins material and the threat behind it are the same.
    const auto attacks = [](Motif motif) {
        return motif == Motif::Threat || motif == Motif::DoubleThreat || motif == Motif::SeveralThreats
            || motif == Motif::CaptureThreat
            || motif == Motif::Interference || motif == Motif::Pressure;
    };
    // Once the mate is certain, material does not matter.
    if ((first.motif == Motif::ForcedMate && winsMaterial(second.motif))
        || (second.motif == Motif::ForcedMate && winsMaterial(first.motif)))
        return true;
    const auto holds = [](Motif motif) { return motif == Motif::Support || motif == Motif::RookBehindPawn; };
    if (holds(first.motif) && holds(second.motif))
        return true;
    if (first.motif == Motif::Pin && second.motif == Motif::Threat && first.pieces[1] == second.pieces[1])
        return true;
    if (attacks(first.motif) && attacks(second.motif))
        return true;
    const auto gains = [](Motif motif) { return winsMaterial(motif) || motif == Motif::Sacrifice; };
    if ((attacks(first.motif) && gains(second.motif)) || (attacks(second.motif) && gains(first.motif)))
        return true;
    return topicOf(first.motif) != 0 && topicOf(first.motif) == topicOf(second.motif);
}

bool endsGame(Motif motif)
{
    return motif <= Motif::MovesWithoutProgress;
}

bool saysLittle(Motif motif)
{
    return motif == Motif::WingPawn || motif == Motif::Support || motif >= Motif::Pressure;
}

bool isDecisive(Motif motif)
{
    return endsGame(motif) || motif == Motif::ForcedMate || motif == Motif::Promotion || winsMaterial(motif);
}

} // namespace core
