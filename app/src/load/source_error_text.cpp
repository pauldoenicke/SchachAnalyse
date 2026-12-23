// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/source_error_text.h"

#include "load/problem_text.h"

#include <QCoreApplication>

namespace {

class SourceProblem
{
    Q_DECLARE_TR_FUNCTIONS(SourceProblem)

public:
    static QString title(const SourceError &error)
    {
        using enum SourceError::Code;
        switch (error.code) {
        case InvalidUsername: return tr("Kein gültiger Name");
        case PlayerNotFound: return tr("Spieler nicht gefunden");
        case AccountClosed: return tr("Konto geschlossen");
        case GameNotFound:
        case GameNotAmongRecent:
        case GameNotArchivedYet: return tr("Partie nicht gefunden");
        case GameNotFinished: return tr("Partie läuft noch");
        case UnsupportedVariant: return tr("Schachvariante");
        case NoConnection: return tr("Keine Verbindung");
        case TimedOut: return tr("Keine Antwort");
        case RateLimited: return tr("Zu viele Anfragen");
        case ServerFailure:
        case InvalidResponse:
        case ResponseTooLarge: return tr("Chess.com hat ein Problem");
        case RedirectRefused:
        case InsecureConnection:
        case TlsUnavailable: return tr("Verbindung nicht sicher");
        case EmptyInput:
        case UnknownInput:
        case UnsupportedLink:
        case InvalidPgn:
        case InvalidFen: break;
        }
        return tr("Das lässt sich nicht laden");
    }

    static QString text(const SourceError &error)
    {
        using enum SourceError::Code;
        switch (error.code) {
        case EmptyInput: return tr("Hier ist noch nichts zum Laden. Gib einen Benutzernamen ein oder füge einen Partie-Link, PGN oder FEN ein.");
        case UnknownInput: return tr("Das ist kein Benutzername, kein Partie-Link und weder PGN noch FEN. Prüfe die Eingabe.");
        case UnsupportedLink: return tr("Dieser Link führt zu keiner Partie auf Chess.com. Öffne die Partie dort und kopiere ihre Adresse.");
        case InvalidUsername: return tr("So kann kein Benutzername heißen. Erlaubt sind Buchstaben ohne Umlaute, Ziffern, „-“ und „_“.");
        case InvalidPgn: return error.pgnIssues.empty()
                ? tr("Darin steht keine Partie. Wähle einen anderen Text oder eine andere Datei.")
                : pgnProblemsText(error.pgnIssues) + u'\n' + tr("Berichtige die Stelle im Text oder wähle eine andere Partie.");
        case InvalidFen: return tr("Diese Stellung geht nicht. %1").arg(fenProblemText(error.fenError));
        case PlayerNotFound: return tr("Diesen Spieler gibt es auf Chess.com nicht. Prüfe die Schreibweise des Benutzernamens.");
        case AccountClosed: return tr("Dieses Konto auf Chess.com ist geschlossen, seine Partien sind nicht mehr abrufbar. Suche nach einem Gegner aus der Partie.");
        case GameNotFound: return tr("Diese Partie ist nicht im Archiv des Spielers. Prüfe den Link und den Benutzernamen.");
        case GameNotAmongRecent: return tr("Diese Partie ist nicht unter den neuesten des Spielers. Suche nach dem Benutzernamen und grenze den Zeitraum ein.");
        case GameNotArchivedYet: return tr("Diese Partie ist gerade erst zu Ende gegangen und noch nicht im Archiv. Versuche es in ein paar Stunden noch einmal.");
        case GameNotFinished: return tr("Diese Partie läuft noch. Laden geht erst, wenn sie beendet ist, damit niemand während des Spiels Hilfe bekommt.");
        case UnsupportedVariant: return tr("Diese Partie ist eine Schachvariante. Laden lässt sich nur normales Schach.");
        case NoConnection: return tr("Chess.com ist nicht erreichbar. Prüfe deine Internetverbindung und versuche es noch einmal.");
        case TimedOut: return tr("Chess.com antwortet nicht. Prüfe deine Internetverbindung und versuche es noch einmal.");
        case RateLimited: return error.retryAfterSeconds > 0
                ? tr("Chess.com nimmt gerade keine weiteren Anfragen an. Versuche es in %1 noch einmal.").arg(duration(error.retryAfterSeconds))
                : tr("Chess.com nimmt gerade keine weiteren Anfragen an. Versuche es in ein paar Minuten noch einmal.");
        case ServerFailure: return tr("Bei Chess.com ist ein Fehler aufgetreten. Versuche es später noch einmal.");
        case InvalidResponse:
        case ResponseTooLarge: return tr("Die Antwort von Chess.com ist nicht lesbar. Versuche es später noch einmal.");
        case RedirectRefused: return tr("Chess.com hat auf eine fremde Adresse verwiesen, deshalb wurde abgebrochen. Prüfe, ob du dich erst im WLAN anmelden musst.");
        case InsecureConnection: return tr("Die Verbindung zu Chess.com ist nicht sicher. Prüfe Datum und Uhrzeit und ob du dich erst im WLAN anmelden musst.");
        case TlsUnavailable: return tr("Auf diesem Gerät fehlt OpenSSL 3 für sichere Verbindungen. Installiere es und starte die App neu.");
        }
        return {};
    }

private:
    static QString duration(int seconds)
    {
        // Abbreviations have no plural.
        return seconds < 90 ? tr("%1 s").arg(seconds) : tr("%1 min").arg((seconds + 59) / 60);
    }
};

} // namespace

QString sourceErrorTitle(const SourceError &error)
{
    return SourceProblem::title(error);
}

QString sourceErrorText(const SourceError &error)
{
    return SourceProblem::text(error);
}
