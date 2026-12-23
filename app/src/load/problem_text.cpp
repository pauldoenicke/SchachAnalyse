// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/problem_text.h"

#include <QCoreApplication>

#include <algorithm>

namespace {

class Problem
{
    Q_DECLARE_TR_FUNCTIONS(Problem)

public:
    static QString of(core::FenError error)
    {
        using enum core::FenError;
        switch (error) {
        case None: return {};
        case WrongFieldCount: return tr("Eine FEN braucht mindestens vier Angaben: Figuren, Zugrecht, Rochade und en passant. Kopiere die ganze Zeile.");
        case InvalidPlacement: return tr("Die Figuren sind nicht lesbar. Nötig sind acht Reihen mit je acht Feldern, getrennt durch „/“.");
        case MissingKing: return tr("Es fehlt ein König. Jede Seite braucht genau einen.");
        case TooManyKings: return tr("Eine Seite hat mehr als einen König. Jede Seite braucht genau einen.");
        case PawnOnLastRank: return tr("Ein Bauer steht auf der ersten oder achten Reihe. Dort darf keiner stehen.");
        case TooManyPieces: return tr("Eine Seite hat mehr Figuren, als in einer Partie möglich sind. Prüfe die Aufstellung.");
        case InvalidSideToMove: return tr("Es ist unklar, wer am Zug ist. An zweiter Stelle muss „w“ oder „b“ stehen.");
        case InvalidCastling: return tr("Die Rochaderechte sind nicht lesbar. Erlaubt sind K, Q, k und q oder „-“.");
        case Chess960Castling: return tr("Chess960 wird nicht unterstützt. Lade eine Stellung aus dem normalen Schach.");
        case ImpossibleCastling: return tr("Eine Rochade ist angegeben, aber König oder Turm steht nicht auf dem Ausgangsfeld. Ersetze die Angabe durch „-“.");
        case InvalidEnPassant: return tr("Das Feld für en passant ist nicht lesbar. Ohne en passant steht dort „-“.");
        case ImpossibleEnPassant: return tr("En passant ist in dieser Stellung nicht möglich. Ersetze die Angabe durch „-“.");
        case InvalidCounter: return tr("Die Zähler am Ende sind keine gültigen Zahlen. Du kannst sie weglassen.");
        case OpponentInCheck: return tr("Der König der Seite, die nicht am Zug ist, steht im Schach. Prüfe, wer am Zug ist.");
        case ImpossibleCheck: return tr("Dieses Schach kann durch keinen Zug entstehen. Prüfe die Aufstellung.");
        }
        return {};
    }

    static QString of(const core::PgnIssue &issue)
    {
        const QString detail = QString::fromStdString(issue.detail).left(40);
        using enum core::PgnProblem;
        switch (issue.problem) {
        case TextTooLong: return tr("Die Datei ist größer als 32 MB. Teile sie in kleinere Dateien auf.");
        case TooManyElements: return tr("Die Datei enthält zu viele Partien. Teile sie in kleinere Dateien auf.");
        case UnsupportedVariant: return tr("Die Schachvariante „%1“ wird nicht unterstützt. Möglich ist nur normales Schach.").arg(detail);
        case InvalidStartPosition: return tr("Die Startstellung ist ungültig. %1").arg(of(issue.fenError));
        case UnclosedComment: return tr("Ein Kommentar ist nicht geschlossen. Es fehlt „}“.");
        case UnclosedVariation: return tr("Eine Variante ist nicht geschlossen. Es fehlt „)“.");
        case UnexpectedVariationEnd: return tr("Hier steht „)“ ohne Anfang. Entferne das Zeichen.");
        case MalformedMove: return tr("„%1“ ist kein lesbarer Zug.").arg(detail);
        case IllegalMove: return tr("Der Zug „%1“ ist in dieser Stellung nicht erlaubt.").arg(detail);
        case AmbiguousMove: return tr("Der Zug „%1“ ist nicht eindeutig, weil mehrere Figuren gemeint sein können.").arg(detail);
        case VariationWithoutMove: return tr("Eine Variante beginnt vor dem ersten Zug und fehlt deshalb.");
        case MalformedHeader: return tr("Eine Angabe im Kopf der Partie ist nicht lesbar.");
        case TooManyHeaders: return tr("Der Kopf der Partie hat zu viele Angaben. Der Rest fehlt.");
        case UnknownSymbol: return tr("Ein unbekanntes Zeichen wurde übersprungen.");
        case UnexpectedResult: return tr("In einer Variante steht ein Ergebnis. Es wurde übersprungen.");
        case MissingResult: return tr("Am Ende fehlt das Ergebnis. Es gilt die Angabe im Kopf der Partie.");
        case ContradictoryResult: return tr("Kopf und Ende nennen verschiedene Ergebnisse. Die Partie gilt als offen.");
        }
        return {};
    }

    static QString placed(const core::PgnIssue &issue)
    {
        return issue.game == 0 ? of(issue) : tr("Partie %1, Zeile %2: %3").arg(issue.game).arg(issue.line).arg(of(issue));
    }

    static QString listed(const std::vector<core::PgnIssue> &issues)
    {
        constexpr std::size_t limit = 3;
        QStringList lines;
        for (std::size_t i = 0; i < std::min(limit, issues.size()); ++i)
            lines << placed(issues[i]);
        if (issues.size() > limit)
            lines << tr("Weitere Hinweise: %1").arg(issues.size() - limit);
        return lines.join(u'\n');
    }
};

} // namespace

QString fenProblemText(core::FenError error)
{
    return Problem::of(error);
}

QString pgnProblemsText(const std::vector<core::PgnIssue> &issues)
{
    return Problem::listed(issues);
}
