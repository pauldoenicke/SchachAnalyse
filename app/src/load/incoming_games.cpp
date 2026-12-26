// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/incoming_games.h"

#include "load/game_loader.h"

#include <utility>

namespace {

// Addresses of the kind file:// would let another app choose any file that this app may read, also its own data. The
// app has a provider itself, for the dialogs of Qt, and never needs a permission for that one.
bool isFromAnotherApp(const IncomingIntent &intent)
{
    // Android ignores the number of a user before the @.
    const QString app = intent.authority.section(u'@', -1);
    return intent.address.startsWith(QStringLiteral("content://"), Qt::CaseInsensitive) && !app.isEmpty()
        && !app.startsWith(QStringLiteral(APP_ID), Qt::CaseInsensitive);
}

// Each one needs a thread and memory, and an app that never delivers keeps both.
constexpr int kMostReading = 3;

} // namespace

IncomingGames::IncomingGames(GameLoader *loader, Reader reader, QObject *parent)
    : QObject(parent), loader_(loader), read_(std::move(reader))
{
}

void IncomingGames::receive(const IncomingIntent &intent)
{
    const bool isShared = intent.action == u"android.intent.action.SEND";
    if (!isShared && intent.action != u"android.intent.action.VIEW")
        return; // The user has only started the app.
    if (!intent.address.isEmpty()) {
        if (!isFromAnotherApp(intent)) {
            loader_->fail(tr("Diese Datei lässt sich auf diesem Weg nicht öffnen. Wähle sie hier mit „PGN-Datei öffnen“."));
            return;
        }
        if (reading_.size() >= kMostReading) {
            loader_->cancel(); // The user wants this file now, and none of those before.
            loader_->fail(tr("Andere Apps haben mehrere Dateien noch nicht geliefert. Warte kurz und versuche es dann noch einmal. Hilft das nicht, starte OwlMate neu."));
            return;
        }
        if (const int number = loader_->awaitFile()) {
            reading_.insert(number);
            read_(number, intent.address);
        }
        return;
    }
    if (isShared && !intent.text.trimmed().isEmpty())
        loader_->loadText(intent.text);
    else
        loader_->fail(tr("Die andere App hat keine Partie mitgeschickt. Teile eine PGN-Datei, PGN als Text oder einen Partie-Link."));
}

void IncomingGames::finishReading(int number, const QString &name, const std::optional<QByteArray> &content)
{
    reading_.remove(number);
    loader_->finishFile(number, name, content);
}
