// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/room_text.h"

#include "game/player.h"

#include <QCoreApplication>

namespace {

class RoomText
{
    Q_DECLARE_TR_FUNCTIONS(RoomText)

public:
    static QString problem(room::RoomProblem problem, bool hasGame)
    {
        using enum room::RoomProblem;
        switch (problem) {
        case NotConnected: return tr("Die Verbindung ist abgebrochen, bevor du beigetreten bist. Bitte deinen Freund um eine neue Einladung.");
        case HostUnreachable: return !hasGame
                ? tr("Der Raum deines Freundes ist nicht mehr erreichbar. Für eine weitere Partie braucht ihr einen neuen.")
                : tr("Dein Freund war über fünf Minuten lang nicht erreichbar, deshalb ist die Partie ohne Ergebnis zu Ende. Verabredet euch für eine neue.");
        case AppOutdated: return tr("Dein Freund hat eine neuere Version von SchachAnalyse. Aktualisiere deine App und lass dich dann noch einmal einladen.");
        case HostOutdated: return tr("Dein Freund hat eine ältere Version von SchachAnalyse. Bitte ihn, die App zu aktualisieren und dich dann noch einmal einzuladen.");
        case WrongSecret: return tr("Diese Einladung passt nicht zum Raum deines Freundes. Bitte ihn um eine neue.");
        case TooManyAttempts: return tr("In diesem Raum gab es zu viele falsche Einladungen, deshalb lässt er niemanden mehr hinein. Bitte deinen Freund, einen neuen Raum zu erstellen.");
        case RoomFull: return tr("In diesem Raum sind schon zwei Spieler. Bitte deinen Freund, einen neuen Raum zu erstellen.");
        case InvalidName: return tr("Mit diesem Spitznamen lässt dich der Raum nicht hinein. Wähle einen anderen und lass dich noch einmal einladen.");
        case SeatLost: return hasGame
                ? tr("Dein Platz in diesem Raum ist weg, deshalb ist die Partie ohne Ergebnis zu Ende. Verabredet euch für eine neue.")
                : tr("Dein Platz in diesem Raum ist weg. Bitte deinen Freund, dich noch einmal einzuladen.");
        case OpenedElsewhere: return tr("Deine Partie wurde an einer anderen Stelle geöffnet und läuft dort weiter. Spiele dort zu Ende oder hole sie hierher zurück.");
        case RefusedByHost:
        case InvalidMessage: return tr("Eure beiden Apps verstehen einander nicht. Aktualisiert beide SchachAnalyse und beginnt mit einer neuen Einladung.");
        case ImpossibleGame: return tr("Von der App deines Freundes kam ein Spielstand, der nicht zu den Regeln passt. Deshalb ist die Partie ohne Ergebnis zu Ende. Aktualisiert beide SchachAnalyse, bevor ihr neu beginnt.");
        case RoomClosed: return hasGame
                ? tr("Dein Freund hat den Raum geschlossen, deshalb ist die Partie ohne Ergebnis zu Ende. Für eine neue braucht ihr einen neuen Raum.")
                : tr("Dein Freund hat den Raum geschlossen. Für eine weitere Partie braucht ihr einen neuen Raum.");
        }
        return {};
    }

    // Nobody plays in a room for a presentation, so the game that comes there is the presented one.
    static QString presentationProblem()
    {
        return tr("Von der App deines Freundes kam eine Partie, die nicht zu den Regeln passt. Deshalb ist die Präsentation zu Ende. Aktualisiert beide SchachAnalyse und beginnt mit einer neuen Einladung.");
    }

    static QString timeControl(const std::optional<room::TimeControl> &control)
    {
        if (!control)
            return tr("Ohne Uhr");
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(control->initial).count();
        const auto increment = std::chrono::duration_cast<std::chrono::seconds>(control->increment).count();
        // Abbreviations have no plural.
        const QString initial = seconds % 60 == 0 ? tr("%1 min").arg(seconds / 60) : tr("%1 s").arg(seconds);
        //: Time for the whole game, and what is added after every move
        return increment > 0 ? tr("%1 + %2 s").arg(initial).arg(increment) : initial;
    }

    static QString result(core::Result result, core::Color ownColor, const QString &friendName)
    {
        switch (result) {
        case core::Result::Open: return tr("Ohne Ergebnis");
        case core::Result::Draw: return tr("Remis");
        case core::Result::WhiteWins:
        case core::Result::BlackWins: break;
        }
        const bool isWon = (result == core::Result::WhiteWins) == (ownColor == core::Color::White);
        return isWon ? tr("Du hast gewonnen") : tr("%1 hat gewonnen").arg(friendName);
    }

    static QString end(const room::GameEnd &end, core::Result result, core::Color ownColor, const QString &friendName)
    {
        const bool isOwnLoss = end.loser == ownColor;
        const bool isDraw = result == core::Result::Draw;
        using enum room::EndReason;
        switch (end.reason) {
        case Checkmate: return isOwnLoss ? tr("%1 hat dich mattgesetzt.").arg(friendName) : tr("Du hast %1 mattgesetzt.").arg(friendName);
        case Stalemate: return tr("Patt: Wer am Zug ist, hat keinen erlaubten Zug und steht nicht im Schach.");
        case InsufficientMaterial: return tr("Keine Seite hat noch genug Figuren für ein Matt.");
        case SeventyFiveMoves: return tr("Seit 75 Zügen wurde weder ein Bauer gezogen noch eine Figur geschlagen.");
        case FivefoldRepetition: return tr("Dieselbe Stellung stand zum fünften Mal auf dem Brett.");
        case FiftyMoves: return tr("Remis beansprucht: Seit 50 Zügen wurde weder ein Bauer gezogen noch eine Figur geschlagen.");
        case ThreefoldRepetition: return tr("Remis beansprucht: Dieselbe Stellung stand zum dritten Mal auf dem Brett.");
        case DrawAgreement: return tr("Ihr habt euch auf Remis geeinigt.");
        case Resignation: return isOwnLoss ? tr("Du hast aufgegeben.") : tr("%1 hat aufgegeben.").arg(friendName);
        case Time:
            if (isDraw)
                return isOwnLoss ? tr("Deine Zeit ist abgelaufen, aber %1 hat nicht genug Figuren für ein Matt.").arg(friendName)
                                 : tr("Die Zeit von %1 ist abgelaufen, aber du hast nicht genug Figuren für ein Matt.").arg(friendName);
            return isOwnLoss ? tr("Deine Zeit ist abgelaufen.") : tr("Die Zeit von %1 ist abgelaufen.").arg(friendName);
        case Abandoned:
            if (!end.loser)
                return tr("Die Verbindung war zu lange unterbrochen.");
            if (isDraw)
                return isOwnLoss ? tr("Du warst über fünf Minuten lang nicht erreichbar, aber %1 hat nicht genug Figuren für ein Matt.").arg(friendName)
                                 : tr("%1 war über fünf Minuten lang nicht erreichbar, aber du hast nicht genug Figuren für ein Matt.").arg(friendName);
            return isOwnLoss ? tr("Du warst über fünf Minuten lang nicht erreichbar.")
                             : tr("%1 war über fünf Minuten lang nicht erreichbar.").arg(friendName);
        case Aborted: return tr("Die Partie endete, bevor beide gezogen haben. Sie zählt nicht.");
        }
        return {};
    }

    static QStringList fairPlay(const room::FairPlayReport &report, core::Color ownColor, const QString &friendName)
    {
        QStringList texts;
        for (const bool own : {true, false}) {
            const core::Color color = own ? ownColor : room::otherColor(ownColor);
            const room::PlayerChecks &checks = report.players[static_cast<std::size_t>(color)];
            const auto append = [&](const QString &text) {
                //: What the checks have shown about the app of the player with this name
                texts << (own ? tr("Deine App: %1").arg(text) : tr("App von %1: %2").arg(friendName, text));
            };
            const auto add = [&](int count, const QString &text) {
                if (count > 0)
                    append(text.arg(count));
            };
            if (checks.timesInBackground > 0)
                append(tr("%1-mal im Hintergrund, zusammen %2").arg(checks.timesInBackground).arg(clockText(checks.timeInBackground)));
            add(checks.analysisUnlocked, tr("%1-mal war die Analyse nicht gesperrt"));
            add(checks.differentGame, tr("%1-mal andere Züge gemeldet"));
            add(checks.differentClock, tr("%1-mal andere Uhrzeiten gemeldet"));
            add(checks.missing, tr("%1-mal keine Antwort trotz Verbindung"));
            add(checks.invalidAnswers, tr("%1-mal eine unpassende Antwort"));
        }
        return texts;
    }
};

} // namespace

QString roomProblemText(room::RoomProblem problem, bool hasGame, bool isPresentation)
{
    if (isPresentation && problem == room::RoomProblem::ImpossibleGame)
        return RoomText::presentationProblem();
    return RoomText::problem(problem, hasGame);
}

QString timeControlText(const std::optional<room::TimeControl> &control)
{
    return RoomText::timeControl(control);
}

QString gameResultText(core::Result result, core::Color ownColor, const QString &friendName)
{
    return RoomText::result(result, ownColor, friendName);
}

QString gameEndText(const room::GameEnd &end, core::Result result, core::Color ownColor, const QString &friendName)
{
    return RoomText::end(end, result, ownColor, friendName);
}

QStringList fairPlayTexts(const room::FairPlayReport &report, core::Color ownColor, const QString &friendName)
{
    return RoomText::fairPlay(report, ownColor, friendName);
}

QString presentedPlayersText(const room::PresentationInfo &info)
{
    const auto nameOf = [](const QString &name) {
        return name.isEmpty() || name == u"?" ? QCoreApplication::translate("RoomText", "Unbekannt") : name;
    };
    return QCoreApplication::translate("RoomText", "%1 – %2").arg(nameOf(info.white), nameOf(info.black));
}

QString presentedDetailsText(const room::PresentationInfo &info)
{
    // PGN writes unknown parts of a date as question marks, for example 1858.??.??.
    const QStringList parts = info.date.split(u'.');
    QString date;
    if (parts.size() == 3 && !parts[0].contains(u'?')) {
        if (parts[1].contains(u'?'))
            date = parts[0];
        else if (parts[2].contains(u'?'))
            date = QStringLiteral("%1.%2").arg(parts[1], parts[0]);
        else
            date = QStringLiteral("%1.%2.%3").arg(parts[2], parts[1], parts[0]);
    }
    // Broken off, so finished, but without a result
    const QString result = info.result == u"1/2-1/2" ? QStringLiteral("½–½")
        : info.result == u"*"                       ? QCoreApplication::translate("RoomText", "Ohne Ergebnis")
                                                    : info.result;
    return date.isEmpty() ? result : QCoreApplication::translate("RoomText", "%1 · %2").arg(result, date);
}
