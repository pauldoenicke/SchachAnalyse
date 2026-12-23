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
    ForcedMate, // number: moves until mate at the latest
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
    Recapture, // piece, captured piece; numbers: material balance after and before
    Pin, // attacker, pinned piece, piece behind it
    EscapedAttack, // piece; square: where it was attacked
    Interference, // moved piece, defender behind it, piece that has lost its protection
    DoubleThreat, // attacker, two targets
    SeveralThreats, // two targets of different attackers
    Threat, // attacker, target
    CaptureThreat, // target; move: the capture, by a piece that did not move itself
    Protection, // protecting piece, protected piece
    BlockedAttack, // piece that moved in between, attacker, protected piece
    SimplifyingTrade, // piece, captured piece of the same worth, by the player with more material
    Trade, // piece, captured piece of the same worth
    NewPassedPawn, // pawn
    AdvancedPassedPawn, // pawn
    Development, // piece
    CenterPawn, // pawn
    OpenedLine, // pawn, piece that can move now
    OpenedLines, // pawn, two pieces that can move now
    CenterControl, // pawn; square: the central square it attacks
    WingPawn, // pawn that crosses the middle at the side
    KingSupportsPawn, // king, passed pawn
    ActiveKing, // king
    Support, // protecting piece, protected piece that is attacked but not in danger
    SeventhRank, // rook
    OpenFile, // rook
    HalfOpenFile, // rook
    RookBehindPawn, // rook, own pawn in front of it
    ConnectedRooks, // both rooks
    TakenSquare, // pawn, minor piece; square: where that piece cannot go any more
    EscapeSquare, // king; square: the new way out
    QueenTradeOffer, // queen, queen of the opponent
    SingleReply, // move: the only legal one
    Capture, // piece, captured piece; numbers as for Recapture
    Check, // attacker, king
    Pressure, // attacker, target that is still protected
    MoreActivity, // piece; numbers: squares it reaches after and before
    PlainMove, // piece; after: what the player has then

    // Only disadvantages
    WeakenedKing, // king, pawn that moved; move: the check that this allows
    LostCastling, // king
    LostTime, // piece that moved again; number: pieces that still wait at home
    WorseStanding, // before and after for the player, the same if it only gets worse within these limits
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
    MaterialGain material = {};
    Standing before = Standing::Equal;
    Standing after = Standing::Equal;
    int number = 0;
    int previousNumber = 0;
};

} // namespace core
