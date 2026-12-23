// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/reason.h"

#include <QString>

// Pieces, sides and material as they appear inside a sentence.
//
// Every form is a complete text of its own, with article and case. The sentences only choose the form by its role,
// so a translation never has to build one from parts: English repeats "the knight on %1" for every role, other
// languages use the case that fits. No form begins with a capital letter, because a translation may need another
// order of the parts. asSentence() takes care of that at the end.
enum class Role {
    Subject, // der Springer auf e5
    Object, // attacks, captures, protects whom: den Springer auf e5
    Recipient, // takes something from whom: dem Springer auf e5
};

QString pieceOnSquare(const core::PlacedPiece &placed, Role role);
// Without the square, for sentences that name it separately: der Springer. Only Subject and Object are used.
QString pieceAlone(core::PieceType type, Role role);
// der angegriffene Springer, as subject
QString attackedPiece(core::PieceType type);
// Refers to the subject of the previous sentence: er, sie
QString piecePronoun(core::PieceType type);
// Two pieces of the same kind as object: die Springer
QString bothPieces(core::PieceType type);
// An offer as object: den Tausch der Springer
QString tradeOf(core::PieceType type);
// The result of a promotion as object: eine Dame
QString newPiece(core::PieceType type);

// Begins with a capital letter. Not for sentences that may begin with the name of a pawn move.
QString asSentence(QString text);

// Weiß or Schwarz, the same in every role
QString sideName(core::Color color);
// As object: einen Bauern, einen Turm für einen Springer
QString materialText(const core::MaterialGain &material);
// Is this gain exactly the piece that the move captures? Otherwise it is only the final result of several moves.
bool isCapturedPiece(const core::MaterialGain &material, const core::MoveInPosition &capture);
QString squareName(core::Square square);
// Up to twelve as a word: drei. For sentences that are about more than one thing.
QString numberWord(int number);
