// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/noun_phrase.h"

#include <QCoreApplication>
#include <QStringList>

#include <cstdlib>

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

QString listed(QStringList pieces)
{
    const QString last = pieces.takeLast();
    return pieces.isEmpty()
        ? last
        : Phrase::tr("%1 und %2", "list of pieces, %1: all but the last, %2: the last one").arg(pieces.join(QStringLiteral(", ")), last);
}

} // namespace

QString pieceOnSquare(const core::PlacedPiece &placed, Role role)
{
    return pieceTemplate(placed.piece.type, role).arg(squareName(placed.square));
}

QString attackedPiece(core::PieceType type)
{
    using enum core::PieceType;
    switch (type) {
    case Pawn: return Phrase::tr("der angegriffene Bauer", "subject");
    case Knight: return Phrase::tr("der angegriffene Springer", "subject");
    case Bishop: return Phrase::tr("der angegriffene Läufer", "subject");
    case Rook: return Phrase::tr("der angegriffene Turm", "subject");
    case Queen: return Phrase::tr("die angegriffene Dame", "subject");
    case King: return Phrase::tr("der angegriffene König", "subject");
    }
    return {};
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

QString tradeOf(core::PieceType type)
{
    using enum core::PieceType;
    switch (type) {
    case Pawn: return Phrase::tr("den Tausch der Bauern", "object");
    case Knight: return Phrase::tr("den Tausch der Springer", "object");
    case Bishop: return Phrase::tr("den Tausch der Läufer", "object");
    case Rook: return Phrase::tr("den Tausch der Türme", "object");
    case Queen: return Phrase::tr("den Tausch der Damen", "object");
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
    QStringList won;
    QStringList given;
    const auto add = [&](int count, const QString &one, const QString &several) {
        if (count != 0)
            (count > 0 ? won : given) << (std::abs(count) == 1 ? one : several.arg(numberWord(std::abs(count))));
    };
    add(material.queens, Phrase::tr("eine Dame", "object, won material"),
        Phrase::tr("%1 Damen", "object, %1: number as a word, always at least two", std::abs(material.queens)));
    add(material.rooks, Phrase::tr("einen Turm", "object, won material"),
        Phrase::tr("%1 Türme", "object, %1: number as a word, always at least two", std::abs(material.rooks)));
    add(material.bishops, Phrase::tr("einen Läufer", "object, won material"),
        Phrase::tr("%1 Läufer", "object, %1: number as a word, always at least two", std::abs(material.bishops)));
    add(material.knights, Phrase::tr("einen Springer", "object, won material"),
        Phrase::tr("%1 Springer", "object, %1: number as a word, always at least two", std::abs(material.knights)));
    add(material.pawns, Phrase::tr("einen Bauern", "object, won material"),
        Phrase::tr("%1 Bauern", "object, %1: number as a word, always at least two", std::abs(material.pawns)));
    if (won.isEmpty())
        return Phrase::tr("Material", "object, won material that cannot be named exactly");
    if (given.isEmpty())
        return listed(won);
    return Phrase::tr("%1 für %2", "%1: list of won pieces, %2: list of pieces given for them, both as object").arg(listed(won), listed(given));
}

bool isCapturedPiece(const core::MaterialGain &material, const core::MoveInPosition &capture)
{
    const std::optional<core::Piece> piece = capture.position.pieceAt(capture.move.to);
    // Only en passant leaves the target square empty.
    return material == core::gainOf(piece ? piece->type : core::PieceType::Pawn);
}

QString numberWord(int number)
{
    switch (number) {
    case 2: return Phrase::tr("zwei", "number inside a sentence");
    case 3: return Phrase::tr("drei", "number inside a sentence");
    case 4: return Phrase::tr("vier", "number inside a sentence");
    case 5: return Phrase::tr("fünf", "number inside a sentence");
    case 6: return Phrase::tr("sechs", "number inside a sentence");
    case 7: return Phrase::tr("sieben", "number inside a sentence");
    case 8: return Phrase::tr("acht", "number inside a sentence");
    case 9: return Phrase::tr("neun", "number inside a sentence");
    case 10: return Phrase::tr("zehn", "number inside a sentence");
    case 11: return Phrase::tr("elf", "number inside a sentence");
    case 12: return Phrase::tr("zwölf", "number inside a sentence");
    default: return QString::number(number);
    }
}

QString squareName(core::Square square)
{
    return QString(QLatin1Char(static_cast<char>('a' + square.file()))) + QLatin1Char(static_cast<char>('1' + square.rank()));
}
