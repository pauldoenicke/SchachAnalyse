// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/noun_phrase.h"

#include <QCoreApplication>

namespace {

struct Phrase
{
    Q_DECLARE_TR_FUNCTIONS(CoachPhrase)
};

QString pieceTemplate(core::PieceType type, Role role)
{
    using enum core::PieceType;
    switch (role) {
    case Role::Subject:
        switch (type) {
        case Pawn: return Phrase::tr("der Bauer auf %1", "subject");
        case Knight: return Phrase::tr("der Springer auf %1", "subject");
        case Bishop: return Phrase::tr("der Läufer auf %1", "subject");
        case Rook: return Phrase::tr("der Turm auf %1", "subject");
        case Queen: return Phrase::tr("die Dame auf %1", "subject");
        case King: return Phrase::tr("der König auf %1", "subject");
        }
        break;
    case Role::Object:
        switch (type) {
        case Pawn: return Phrase::tr("den Bauern auf %1", "object");
        case Knight: return Phrase::tr("den Springer auf %1", "object");
        case Bishop: return Phrase::tr("den Läufer auf %1", "object");
        case Rook: return Phrase::tr("den Turm auf %1", "object");
        case Queen: return Phrase::tr("die Dame auf %1", "object");
        case King: return Phrase::tr("den König auf %1", "object");
        }
        break;
    case Role::Recipient:
        switch (type) {
        case Pawn: return Phrase::tr("dem Bauern auf %1", "indirect object");
        case Knight: return Phrase::tr("dem Springer auf %1", "indirect object");
        case Bishop: return Phrase::tr("dem Läufer auf %1", "indirect object");
        case Rook: return Phrase::tr("dem Turm auf %1", "indirect object");
        case Queen: return Phrase::tr("der Dame auf %1", "indirect object");
        case King: return Phrase::tr("dem König auf %1", "indirect object");
        }
        break;
    }
    return {};
}

} // namespace

QString pieceOnSquare(const core::PlacedPiece &placed, Role role)
{
    return pieceTemplate(placed.piece.type, role).arg(squareName(placed.square));
}

QString pieceAlone(core::PieceType type, Role role)
{
    using enum core::PieceType;
    const bool subject = role == Role::Subject;
    switch (type) {
    case Pawn: return subject ? Phrase::tr("der Bauer", "subject") : Phrase::tr("den Bauern", "object");
    case Knight: return subject ? Phrase::tr("der Springer", "subject") : Phrase::tr("den Springer", "object");
    case Bishop: return subject ? Phrase::tr("der Läufer", "subject") : Phrase::tr("den Läufer", "object");
    case Rook: return subject ? Phrase::tr("der Turm", "subject") : Phrase::tr("den Turm", "object");
    case Queen: return subject ? Phrase::tr("die Dame", "subject") : Phrase::tr("die Dame", "object");
    case King: return subject ? Phrase::tr("der König", "subject") : Phrase::tr("den König", "object");
    }
    return {};
}

QString piecePronoun(core::PieceType type)
{
    using enum core::PieceType;
    switch (type) {
    case Pawn: return Phrase::tr("er", "pronoun for a pawn");
    case Knight: return Phrase::tr("er", "pronoun for a knight");
    case Bishop: return Phrase::tr("er", "pronoun for a bishop");
    case Rook: return Phrase::tr("er", "pronoun for a rook");
    case Queen: return Phrase::tr("sie", "pronoun for a queen");
    case King: return Phrase::tr("er", "pronoun for a king");
    }
    return {};
}

QString bothPieces(core::PieceType type)
{
    using enum core::PieceType;
    switch (type) {
    case Pawn: return Phrase::tr("die Bauern", "object, one of each side");
    case Knight: return Phrase::tr("die Springer", "object, one of each side");
    case Bishop: return Phrase::tr("die Läufer", "object, one of each side");
    case Rook: return Phrase::tr("die Türme", "object, one of each side");
    case Queen: return Phrase::tr("die Damen", "object, one of each side");
    case King: break;
    }
    return {};
}

QString newPiece(core::PieceType type)
{
    using enum core::PieceType;
    switch (type) {
    case Knight: return Phrase::tr("einen Springer", "object, result of a promotion");
    case Bishop: return Phrase::tr("einen Läufer", "object, result of a promotion");
    case Rook: return Phrase::tr("einen Turm", "object, result of a promotion");
    case Queen: return Phrase::tr("eine Dame", "object, result of a promotion");
    case Pawn:
    case King: break;
    }
    return {};
}

QString asSentence(QString text)
{
    text[0] = text[0].toUpper();
    return text;
}

QString sideName(core::Color color)
{
    return color == core::Color::White ? Phrase::tr("Weiß") : Phrase::tr("Schwarz");
}

QString materialText(const core::MaterialGain &material)
{
    using enum core::MaterialGain::Amount;
    switch (material.amount) {
    case Pawn: return Phrase::tr("einen Bauern", "object, won material");
    case TwoPawns: return Phrase::tr("zwei Bauern", "object, won material");
    case MinorPiece: return Phrase::tr("eine Leichtfigur", "object, won material");
    case Exchange: return Phrase::tr("die Qualität", "object, a rook for a minor piece");
    case Rook: return Phrase::tr("einen Turm", "object, won material");
    case Queen: return Phrase::tr("die Dame", "object, won material");
    case Other: break;
    case None: return {};
    }
    return material.pawns < 2 ? Phrase::tr("etwas Material", "object, won material")
                              : Phrase::tr("Material im Wert von %n Bauern", "object, always at least two", material.pawns);
}

QString squareName(core::Square square)
{
    return QString(QLatin1Char(static_cast<char>('a' + square.file()))) + QLatin1Char(static_cast<char>('1' + square.rank()));
}
