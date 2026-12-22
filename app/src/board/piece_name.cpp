// SPDX-License-Identifier: GPL-3.0-or-later
#include "board/piece_name.h"

#include <QCoreApplication>

QString pieceCode(const core::Piece &piece)
{
    static constexpr char letters[] = {'P', 'N', 'B', 'R', 'Q', 'K'};
    return QLatin1Char(piece.color == core::Color::White ? 'w' : 'b')
        + QString(QLatin1Char(letters[static_cast<int>(piece.type)]));
}

QString pieceName(const core::Piece &piece)
{
    const bool white = piece.color == core::Color::White;
    // Complete names, because adjectives depend on the gender of the noun.
    switch (piece.type) {
    case core::PieceType::Pawn:
        return white ? QCoreApplication::translate("Piece", "Weißer Bauer") : QCoreApplication::translate("Piece", "Schwarzer Bauer");
    case core::PieceType::Knight:
        return white ? QCoreApplication::translate("Piece", "Weißer Springer") : QCoreApplication::translate("Piece", "Schwarzer Springer");
    case core::PieceType::Bishop:
        return white ? QCoreApplication::translate("Piece", "Weißer Läufer") : QCoreApplication::translate("Piece", "Schwarzer Läufer");
    case core::PieceType::Rook:
        return white ? QCoreApplication::translate("Piece", "Weißer Turm") : QCoreApplication::translate("Piece", "Schwarzer Turm");
    case core::PieceType::Queen:
        return white ? QCoreApplication::translate("Piece", "Weiße Dame") : QCoreApplication::translate("Piece", "Schwarze Dame");
    case core::PieceType::King:
        return white ? QCoreApplication::translate("Piece", "Weißer König") : QCoreApplication::translate("Piece", "Schwarzer König");
    }
    return {};
}
