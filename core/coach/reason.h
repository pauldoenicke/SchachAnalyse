// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/attacks.h"
#include "core/coach/material_gain.h"
#include "core/coach/standing.h"

#include <optional>
#include <vector>

namespace core {

// What can be said about a move, the most important first. The pieces of a Reason are listed in the comments.
// Pieces stand where they are after the move, captured ones where they were.
enum class Motif {
    Checkmate, // attacker, king
    BackRankMate, // attacker, king behind its own pawns
    Stalemate, // king without a move
    InsufficientMaterial,
    RepeatedPosition,
    MovesWithoutProgress,
    ForcedMate, // number: moves until mate at the latest, only a few
    Sacrifice, // offered piece; after: what the player still has if the opponent accepts; number as for ForcedMate or 0
    OnlyLegalMove,
    OnlyGoodMove, // before: after the second-best move, after: after this one
    Promotion, // new piece
    Fork, // attacker, the target that is lost, the other target
    DiscoveredAttack, // moved piece, attacker behind it, target that is lost
    Skewer, // attacker, piece in front, piece behind it that is lost
    RemovedDefender, // captured defender, the piece it protected and that is lost
    OverloadedDefender, // defender, captured piece, second piece it protected and that is lost
    CapturedLoosePiece, // attacker, captured piece without protection
    KingsideCastling, // king, rook
    QueensideCastling, // king, rook
    MaterialGain, // material
    DoubleCheck, // both attackers, king
    DiscoveredCheck, // moved piece, attacker, king
    AvertedMate, // move: the mate that was threatened
    MateThreat, // move: the threat
    KingLosesCastling, // king of the opponent, who has to move it
    CheckCapturesAttacker, // piece, captured attacker
    CheckBlocked, // piece, attacker
    CheckEvaded, // king
    SimplifyingTrade, // piece, captured piece of the same worth, by the player with more material
    Trade, // piece, captured piece of the same worth
    Recapture, // piece, captured piece; numbers: material balance after and before
    Capture, // piece, captured piece; numbers as for Recapture
    Check, // attacker, king
    EscapedAttack, // piece
    Pin, // attacker, pinned piece, piece behind it
    AttacksPinnedPiece, // attacker, piece that is pinned by another one
    Interference, // moved piece, defender behind it, piece that has lost its protection
    DoubleThreat, // attacker, two targets
    SeveralThreats, // two targets of different attackers
    Threat, // attacker, target
    CaptureThreat, // target; move: the capture, by a piece that did not move itself
    Protection, // protecting piece, protected piece
    BlockedAttack, // piece that moved in between, attacker, protected piece
    ReleasedPin, // piece that was pinned
    TradeOffer, // piece, piece of the same kind that may take it

    // What the player gets out of the line later on
    LaterGain, // material; move: the capture that decides
    LaterMateThreat, // move: with which mate is threatened; followUp: the mate
    LaterThreat, // attacker, target; move: with which it is attacked
    KingHunt, // king of the opponent; move: the first check; number: checks
    LaterCastlingLoss, // king of the opponent; move: after which it has to move
    LaterPassedPawn, // pawn; move: after which it is passed
    LaterPawnEndgame, // move: the capture after which only kings and pawns are left
    KingInvades, // king
    MoreDevelopment, // number: pieces of the opponent that still wait at home
    GainedTime, // two moves of the player that attack a piece; move: the first one; number: attacks that are evaded

    // Good places and plans. For a weak move, they are no excuse.
    OfferedPawn, // pawn
    NewPassedPawn, // pawn
    AdvancedPassedPawn, // pawn; number: moves until it promotes
    KingSupportsPawn, // king, own passed pawn
    StopsPassedPawn, // piece in front of it, passed pawn of the opponent
    KingHeadsForPawn, // king, pawn that it captures in the line
    Opposition, // both kings; the opponent has to give way
    ActiveKing, // king
    PreparesCastling,
    Development, // piece
    CenterPawn, // pawn
    SupportsAdvance, // piece; move: the pawn move
    SeventhRank, // rook
    OpenFile, // rook
    HalfOpenFile, // rook
    DoubledRooks, // both rooks on one file
    RookBehindPassedPawn, // rook, passed pawn of either side
    AimsAtKing, // piece, king of the opponent
    CentralKnight, // knight
    PawnStorm, // pawn, king of the opponent
    Preparation, // move: what has only become possible now
    OpenedLines, // pawn, one or two pieces that can move now
    PawnLever, // pawn, pawn of the opponent that it attacks
    CenterControl, // pawn; square: the central square it attacks
    CoversPiece, // piece, own piece that nothing protected before
    Route, // piece; square: where it goes next
    ConnectedRooks, // both rooks
    TakenSquare, // pawn, minor piece; square: where that piece cannot go any more
    EscapeSquare, // king; square: the new way out

    Plan, // moves: reply of the opponent; followUp: next move of the player
    PlainMove, // piece; after: what the player has then; moves as for Plan, as far as there are any

    // Only disadvantages
    WeakenedKing, // king, pawn that moved; move: the check that this allows
    LostCastling, // king
    LostTime, // piece that moved again; number: pieces that still wait at home
    DoubledPawns, // both pawns; move: the capture that leads to them
    WorseStanding, // before and after for the player; move: the best reply, if there is one

    // Only for the better move
    PreventsCapture, // move: the capture that is impossible or does not pay off then
};

struct MoveInPosition
{
    Position position; // before the move
    Move move;
};

struct Reason
{
    Motif motif;
    Color player; // who made the move
    std::vector<PlacedPiece> pieces = {};
    std::optional<Square> square = std::nullopt;
    std::optional<MoveInPosition> move = std::nullopt;
    std::optional<MoveInPosition> followUp = std::nullopt;
    MaterialGain material = {};
    Standing before = Standing::Equal;
    Standing after = Standing::Equal;
    int number = 0;
    int previousNumber = 0;
};

} // namespace core
