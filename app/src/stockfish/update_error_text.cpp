// SPDX-License-Identifier: GPL-3.0-or-later
#include "stockfish/update_error_text.h"

#include <QCoreApplication>
#include <QLocale>

namespace {

struct Text
{
    Q_DECLARE_TR_FUNCTIONS(UpdateError)
};

} // namespace

QString updateErrorText(const UpdateError &error, const QString &version)
{
    switch (error.code) {
    case UpdateError::Code::NoConnection:
        return Text::tr("GitHub ist nicht erreichbar. Prüfe die Internetverbindung und versuche es noch einmal.");
    case UpdateError::Code::ConnectionLost:
        return Text::tr("Die Verbindung ist abgebrochen. Du kannst den Download fortsetzen.");
    case UpdateError::Code::InsecureConnection:
        return Text::tr("Es kommt keine sichere Verbindung zu GitHub zustande. Prüfe Datum und Uhrzeit des Geräts und dein Netzwerk.");
    case UpdateError::Code::RedirectRefused:
        return Text::tr("Der Download führt zu einer fremden Adresse. SchachAnalyse hat ihn deshalb abgebrochen.");
    case UpdateError::Code::RateLimited:
        if (error.retryAt.isValid())
            return Text::tr("GitHub beantwortet gerade keine weiteren Anfragen. Versuche es ab %1 Uhr noch einmal.")
                .arg(QLocale(QLocale::German).toString(error.retryAt.toLocalTime().addSecs(59).time(), QStringLiteral("HH:mm")));
        return Text::tr("GitHub beantwortet gerade keine weiteren Anfragen. Versuche es in einer Stunde noch einmal.");
    case UpdateError::Code::ServerFailure:
        return Text::tr("GitHub hat gerade ein Problem. Versuche es später noch einmal.");
    case UpdateError::Code::InvalidAnswer:
        return Text::tr("Die Antwort von GitHub ist nicht lesbar. Versuche es später noch einmal.");
    case UpdateError::Code::NoFile:
        return Text::tr("Stockfish %1 ist erschienen, aber ohne eine passende Datei für dieses System. Aktualisiere SchachAnalyse, sobald es "
                  "eine neue Version gibt.").arg(version);
    case UpdateError::Code::NoChecksum:
        return Text::tr("GitHub nennt für Stockfish %1 keine Prüfsumme. Ohne sie installiert SchachAnalyse nichts. Versuche es später noch "
                  "einmal.").arg(version);
    case UpdateError::Code::WrongChecksum:
        return Text::tr("Die geladene Datei stimmt nicht mit der Prüfsumme von GitHub überein und wurde gelöscht. Lade Stockfish %1 noch "
                  "einmal.").arg(version);
    case UpdateError::Code::TooLarge:
        return Text::tr("Die Datei von Stockfish %1 ist unerwartet groß und wurde nicht installiert.").arg(version);
    case UpdateError::Code::DamagedArchive:
        return Text::tr("Die Datei von Stockfish %1 hat nicht den erwarteten Inhalt und wurde gelöscht. Aktualisiere SchachAnalyse, falls das "
                  "so bleibt.").arg(version);
    case UpdateError::Code::UnsafeArchive:
        return Text::tr("Die Datei von Stockfish %1 enthält verdächtige Einträge und wurde gelöscht.").arg(version);
    case UpdateError::Code::NoSpace:
        return Text::tr("Für Stockfish %1 ist nicht genug Speicherplatz frei. Schaffe Platz und versuche es noch einmal.").arg(version);
    case UpdateError::Code::CannotWrite:
        return Text::tr("Stockfish %1 lässt sich nicht speichern. Prüfe den freien Speicherplatz und die Schreibrechte für deinen "
                  "Benutzerordner.").arg(version);
    case UpdateError::Code::TrialFailed:
        return Text::tr("Stockfish %1 hat den Probelauf auf diesem Gerät nicht bestanden und wurde wieder entfernt. Deine bisherige Version "
                  "bleibt aktiv.").arg(version);
    case UpdateError::Code::Busy:
        return Text::tr("Ein anderes Fenster von SchachAnalyse ändert gerade die installierten Versionen. Versuche es gleich noch einmal.");
    }
    return {};
}
