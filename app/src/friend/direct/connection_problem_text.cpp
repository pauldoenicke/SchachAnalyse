// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/connection_problem_text.h"

#include <QCoreApplication>

namespace {

class ConnectionProblem
{
    Q_DECLARE_TR_FUNCTIONS(ConnectionProblem)

public:
    static QString text(connections::PairingProblem problem)
    {
        using enum connections::PairingProblem;
        switch (problem) {
        case Expired: return tr("Die Einladung ist abgelaufen, weil keine Antwort kam. Erstelle eine neue und schicke sie deinem Freund.");
        case NoNetwork: return tr("Dieses Gerät ist mit keinem Netz verbunden. Verbinde es mit dem WLAN oder dem Internet und versuche es noch einmal.");
        case NoDirectWay: return tr("Zwischen euren beiden Netzen gibt es keinen direkten Weg. Geht beide in dasselbe WLAN oder wechselt auf einer Seite das Netz, zum Beispiel zu einem Hotspot. Dann braucht ihr eine neue Einladung.");
        }
        return {};
    }

    static QString text(connections::TextProblem problem, bool isHost)
    {
        using enum connections::TextProblem;
        switch (problem) {
        case NothingFound: return isHost
                ? tr("In diesem Text steckt keine Antwort. Kopiere die ganze Nachricht deines Freundes und füge sie hier ein.")
                : tr("In diesem Text steckt keine Einladung. Kopiere die ganze Nachricht deines Freundes und füge sie hier ein.");
        case Incomplete: return tr("Am Ende des Textes fehlt etwas. Kopiere die ganze Nachricht noch einmal.");
        case Damaged: return tr("Der Text wurde unterwegs verändert. Kopiere die ganze Nachricht noch einmal oder lass sie dir auf einem anderen Weg schicken.");
        case OtherVersion: return tr("Eine eurer beiden Apps ist zu alt für diesen Text. Aktualisiert beide SchachAnalyse und beginnt mit einer neuen Einladung.");
        case AnswerInsteadOfInvitation: return tr("Das ist eine Antwort und keine Einladung. Schicke sie deinem Freund, der dich eingeladen hat, oder füge seine Einladung ein.");
        case InvitationInsteadOfAnswer: return tr("Das ist eine Einladung und keine Antwort. Schicke sie deinem Freund und füge hier ein, was er dir zurückschickt.");
        // Only the host decides about that.
        case Expired: return tr("Deine Einladung ist abgelaufen. Erstelle eine neue und schicke sie deinem Freund.");
        case OtherInvitation: return tr("Diese Antwort gehört zu einer älteren Einladung. Schicke deinem Freund die Einladung, die du hier siehst, und warte auf seine neue Antwort.");
        case OtherRoom: return tr("Diese Einladung gehört zu einem anderen Raum. Deine Partie bleibt davon unberührt. Bitte deinen Freund um eine neue Einladung aus dem Raum eurer Partie.");
        case NotExpected: return isHost
                ? tr("Gerade wird keine Antwort gebraucht. Warte auf die Verbindung oder erstelle eine neue Einladung.")
                : tr("Gerade wird keine Einladung gebraucht, denn ihr seid schon verbunden.");
        }
        return {};
    }
};

} // namespace

QString pairingProblemText(connections::PairingProblem problem)
{
    return ConnectionProblem::text(problem);
}

QString textProblemText(connections::TextProblem problem, connections::Side side)
{
    return ConnectionProblem::text(problem, side == connections::Side::Host);
}
