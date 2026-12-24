// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/effects.h"

#include "core/coach/activity.h"
#include "core/coach/consequences.h"
#include "core/coach/endgame_king.h"
#include "core/coach/exchanges.h"
#include "core/coach/king_play.h"
#include "core/coach/pawns.h"
#include "core/coach/plans.h"
#include "core/coach/tactics.h"
#include "core/coach/threats.h"
#include "core/evaluation/sacrifice.h"

#include <array>

namespace core {

namespace {

// Index of the position in the line after the next move of the player
constexpr std::size_t kNextMove = 2;

std::optional<Reason> findStalemate(const PlayedLine &line)
{
    if (line.after().ending() != Ending::Stalemate)
        return std::nullopt;
    return Reason{.motif = Motif::Stalemate, .player = line.player(),
                  .pieces = {{{line.opponent(), PieceType::King}, line.after().kingSquare(line.opponent())}}};
}

std::optional<Reason> findForcedMate(const PlayedLine &line, const Outlook &outlook)
{
    if (!isShortMate(outlook.score, line.player()) || line.after().legalMoves().empty())
        return std::nullopt;
    return Reason{.motif = Motif::ForcedMate, .player = line.player(), .number = std::get<Mate>(outlook.score).moves};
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
    // Whoever answers a check has no choice, so another piece that hangs is no offer.
    if (!offered || (line.before().inCheck() && offered->square != line.move().to))
        return std::nullopt;
    return Reason{.motif = Motif::Sacrifice, .player = line.player(), .pieces = {*offered}, .after = after,
                  .number = isShortMate(outlook.score, line.player()) ? mate->moves : 0};
}

// Is the player ahead as soon as both sides have finished capturing on this square?
bool gainsByCapture(const PlayedLine &line)
{
    if (!line.captured() || !line.gainsFrom(0))
        return false;
    std::size_t recaptures = 0;
    while (recaptures < line.continuation().size() && line.continuation()[recaptures].to == line.move().to)
        ++recaptures;
    return line.gainAlongLine().position <= recaptures;
}

std::optional<Reason> findMaterialGain(const PlayedLine &line)
{
    if (!gainsByCapture(line))
        return std::nullopt;
    return Reason{.motif = Motif::MaterialGain, .player = line.player(), .material = line.gainByCapture()};
}

// The gain follows with one of the next moves, and only because of this one.
std::optional<Reason> findCausedGain(const PlayedLine &line)
{
    const GainAlongLine &found = line.gainAlongLine();
    // The answer to a check is forced, so the gain comes from an earlier move.
    if (found.gain.worth == 0 || line.before().inCheck())
        return std::nullopt;
    if (line.captured() ? gainsByCapture(line) : !line.gainsFrom(kNextMove))
        return std::nullopt;
    const int alreadyThere = winnableMaterial(line.before());
    if (found.gain.worth <= alreadyThere || (line.nextThreat() && winnableMaterial(*line.nextThreat()) <= alreadyThere))
        return std::nullopt;
    for (const Reason &reason : consequencesOf(line, line.player())) {
        // That a pawn is about to promote is a motif of its own.
        if (reason.motif == Motif::LaterGain && reason.move->move != line.move() && !reason.move->move.promotion)
            return reason;
    }
    return std::nullopt;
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
        return 2;
    case Motif::CheckEvaded:
    case Motif::CheckBlocked:
    case Motif::CheckCapturesAttacker:
    case Motif::OnlyLegalMove:
        return 3;
    case Motif::OfferedPawn:
    case Motif::NewPassedPawn:
    case Motif::AdvancedPassedPawn:
    case Motif::CenterPawn:
    case Motif::CenterControl:
    case Motif::PawnLever:
    case Motif::PawnStorm:
    case Motif::TakenSquare:
    case Motif::EscapeSquare:
        return 4;
    case Motif::Development:
    case Motif::SeventhRank:
    case Motif::OpenFile:
    case Motif::HalfOpenFile:
    case Motif::DoubledRooks:
    case Motif::RookBehindPassedPawn:
    case Motif::CentralKnight:
    case Motif::Route:
        return 5;
    case Motif::ActiveKing:
    case Motif::Opposition:
    case Motif::StopsPassedPawn:
    case Motif::KingSupportsPawn:
    case Motif::KingHeadsForPawn:
        return 6;
    case Motif::PreparesCastling:
    case Motif::SupportsAdvance:
    case Motif::Preparation:
    case Motif::OpenedLines:
        return 7;
    default:
        return 0;
    }
}

} // namespace

Effects effectsOf(const PlayedLine &line, const Outlook &outlook)
{
    // Whatever a lost side still captures does not win anything, and its small successes do not count.
    const bool isLost = standingOf(outlook.score, line.player()) == Standing::Lost;
    Effects effects;
    for (const std::optional<Reason> &found : std::array{
             findMate(line), findStalemate(line), findForcedMate(line, outlook), findSacrifice(line, outlook),
             findPromotion(line), findFork(line), findDiscoveredAttack(line), findSkewer(line),
             findRemovedDefender(line), findOverloadedDefender(line), findCapturedLoosePiece(line),
             findMaterialGain(line), findCastling(line), findAvertedMate(line), findMateThreat(line),
             findKingLosesCastling(line), findCheck(line), findCheckAnswer(line),
             findTrade(line, standingOf(outlook.score, line.player())), findRecapture(line), findCapture(line),
             findEscapedAttack(line), findPin(line), findAttackOnPinnedPiece(line), findInterference(line), findThreat(line), findProtection(line),
             findBlockedAttack(line), findReleasedPin(line), findTradeOffer(line), findCausedGain(line), findOfferedPawn(line),
             findPassedPawn(line), findKingSupportsPawn(line), findStoppedPassedPawn(line), findKingHeadsForPawn(line),
             findOpposition(line), findActiveKing(line), findPreparedCastling(line), findDevelopment(line), findCenterPawn(line),
             findSupportedAdvance(line), findRookPlace(line), findDoubledRooks(line), findRookBehindPassedPawn(line),
             findAimAtKing(line), findCentralKnight(line), findPawnStorm(line), findPreparation(line), findPawnLever(line),
             findOpenedLines(line), findCenterControl(line), findCoveredPiece(line), findRoute(line), findConnectedRooks(line),
             findTakenSquare(line), findEscapeSquare(line)}) {
        const bool isTooLate = found && found->motif == Motif::AvertedMate && isShortMate(outlook.score, line.opponent());
        const bool isTrifle = found && found->motif == Motif::ReleasedPin && found->pieces[0].piece.type == PieceType::Pawn;
        if (found && !isTooLate && !(isLost && (winsMaterial(found->motif) || found->motif == Motif::LaterGain
                                       || isTrifle)))
            effects.emplace(found->motif, *found);
    }
    // The opponent decides whether to take, so there is no certain gain.
    if (effects.contains(Motif::Sacrifice))
        effects.erase(Motif::MaterialGain);
    // A trade is no gain, so the capture alone would sound like too much.
    if (effects.contains(Motif::Trade) || effects.contains(Motif::SimplifyingTrade))
        effects.erase(Motif::Capture);
    Reason plain{.motif = Motif::PlainMove, .player = line.player(), .pieces = {line.moved()},
                 .after = standingOf(outlook.score, line.player())};
    if (!line.continuation().empty())
        plain.move = MoveInPosition{line.after(), line.continuation().front()};
    if (const std::optional<Reason> plan = findPlan(line))
        plain.followUp = plan->followUp;
    effects.emplace(Motif::PlainMove, plain);
    return effects;
}

bool overlap(const Reason &first, const Reason &second)
{
    if (first.motif == second.motif)
        return true;
    const auto captures = [](Motif motif) {
        return motif == Motif::Promotion || motif == Motif::CheckCapturesAttacker || motif == Motif::Recapture
            || motif == Motif::Trade || motif == Motif::SimplifyingTrade || motif == Motif::Capture;
    };
    if (captures(first.motif) && captures(second.motif))
        return true;
    if ((first.motif == Motif::CheckCapturesAttacker && winsMaterial(second.motif))
        || (second.motif == Motif::CheckCapturesAttacker && winsMaterial(first.motif)))
        return true;
    if ((winsMaterial(first.motif) || first.motif == Motif::Sacrifice) && second.motif == Motif::LaterGain)
        return true;
    // Once the mate is certain, neither material nor castling matters.
    const auto pales = [](Motif motif) {
        return winsMaterial(motif) || motif == Motif::LaterGain || motif == Motif::KingLosesCastling;
    };
    if ((first.motif == Motif::ForcedMate && pales(second.motif)) || (second.motif == Motif::ForcedMate && pales(first.motif)))
        return true;
    if (first.motif == Motif::Fork && second.motif == Motif::Check)
        return true; // The king is one of the targets.
    // Attacking a pawn and going there are the same, and so are covering a piece now and covering it against an attack.
    const auto sameTarget = [&](Motif one, Motif two) {
        return first.motif == one && second.motif == two && first.pieces[1] == second.pieces[1];
    };
    if (sameTarget(Motif::Threat, Motif::KingHeadsForPawn) || sameTarget(Motif::Threat, Motif::StopsPassedPawn)
        || sameTarget(Motif::Protection, Motif::CoversPiece))
        return true;
    if (first.motif == Motif::Pin && second.motif == Motif::Threat && first.pieces[1] == second.pieces[1])
        return true;
    const auto attacks = [](Motif motif) {
        return (motif >= Motif::AttacksPinnedPiece && motif <= Motif::CaptureThreat) || motif == Motif::PawnLever;
    };
    if (attacks(first.motif) && attacks(second.motif))
        return true;
    // An attack that wins material and the threat behind it are the same.
    const auto gains = [](Motif motif) {
        return winsMaterial(motif) || motif == Motif::LaterGain || motif == Motif::Sacrifice;
    };
    if ((attacks(first.motif) && gains(second.motif)) || (attacks(second.motif) && gains(first.motif)))
        return true;
    return topicOf(first.motif) != 0 && topicOf(first.motif) == topicOf(second.motif);
}

bool endsGame(Motif motif)
{
    return motif <= Motif::MovesWithoutProgress;
}

bool isMate(Motif motif)
{
    return motif == Motif::Checkmate || motif == Motif::BackRankMate || motif == Motif::ForcedMate;
}

bool isDecisive(Motif motif)
{
    return endsGame(motif) || motif == Motif::ForcedMate || motif == Motif::Promotion || winsMaterial(motif);
}

bool leavesQuestions(Motif motif)
{
    return motif == Motif::Check || motif == Motif::CheckEvaded || motif == Motif::OnlyGoodMove || motif == Motif::Capture;
}

} // namespace core
