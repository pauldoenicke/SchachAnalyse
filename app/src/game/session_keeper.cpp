// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/session_keeper.h"

#include "core/notation/pgn_reader.h"
#include "game/game_session.h"

#include <QGuiApplication>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <chrono>
#include <utility>

using namespace std::chrono_literals;

namespace {

// Several changes that belong together are stored once.
constexpr auto kDelay = 500ms;
// Whatever makes the app crash does so before.
constexpr auto kStartTakes = 5s;

// Names of the files that were put aside and that the user has dismissed the message about. The message depends on the
// files themselves, so nothing gets lost in silence if the app ends in between.
const auto kDismissedKey = QStringLiteral("session/dismissed");

// A game that says nothing does not have to come back. The app starts with an empty board anyway.
bool isEmpty(const KeptGame &kept)
{
    return !kept.isModified && kept.game.mainLine().size() == 1 && kept.game.node(core::Game::kStart).children.empty()
        && kept.game.headers().empty() && kept.game.node(core::Game::kStart).position.fen() == core::Position().fen();
}

} // namespace

SessionKeeper::SessionKeeper(GameSession *session, QObject *parent) : QObject(parent), session_(session)
{
    soon_.setSingleShot(true);
    soon_.setInterval(kDelay);
    connect(&soon_, &QTimer::timeout, this, &SessionKeeper::store);
    started_.setSingleShot(true);
    started_.setInterval(kStartTakes);
    connect(&started_, &QTimer::timeout, this, [this] { store_->confirmStart(); });
}

SessionKeeper *SessionKeeper::create(QQmlEngine *engine, QJSEngine *)
{
    return new SessionKeeper(engine->singletonInstance<GameSession *>("OwlMate", "GameSession"));
}

void SessionKeeper::restore()
{
    store_.emplace(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    if (store_->beginStart()) {
        RestoredSession restored = store_->load();
        if (!restored.session.games.empty())
            session_->restore(std::move(restored.session.games));
        view_ = shownView_ = restored.session.view;
        flipped_ = shownFlipped_ = restored.session.flipped;
        hasLosses_ = !restored.isWhole;
    } else {
        hasLosses_ = true;
    }
    // What could be restored is only in the file that is aside now.
    if (hasLosses_)
        store();
    lookAside();
    started_.start();

    for (const auto signal : {&GameSession::positionChanged, &GameSession::modifiedChanged, &GameSession::fileChanged,
                              &GameSession::coveredChanged})
        connect(session_, signal, this, &SessionKeeper::storeSoon);
    connect(session_, &GameSession::gameChanged, this, &SessionKeeper::storeEnd);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        // Everything but in front of all others. Nobody knows whether another chance follows.
        if (state != Qt::ApplicationActive && store() && started_.isActive()) {
            started_.stop();
            store_->confirmStart();
        }
    });
}

void SessionKeeper::remember(const QString &view, bool flipped)
{
    if (view == shownView_ && flipped == shownFlipped_)
        return;
    shownView_ = view;
    shownFlipped_ = flipped;
    storeSoon();
}

void SessionKeeper::storeSoon()
{
    // Not later with every change, otherwise a series of them would never be stored.
    if (store_ && !soon_.isActive())
        soon_.start();
}

// The seat of a game against a friend is deleted right after its end. From then on, only this file knows the game.
void SessionKeeper::storeEnd()
{
    if (session_->isLive() && session_->game().isFinished())
        store();
    else
        storeSoon();
}

bool SessionKeeper::makeRoom()
{
    if (!hasLosses_)
        return true;
    if (store_->putAside().isEmpty())
        return false;
    hasLosses_ = false;
    lookAside();
    return true;
}

void SessionKeeper::lookAside()
{
    const QStringList dismissed = QSettings().value(kDismissedKey).toStringList();
    hasUnknownFiles_ = false;
    hasUnreadFiles_ = false;
    lostGames_.clear();
    filesAside_ = store_->filesAside();
    for (const QString &name : std::as_const(filesAside_)) {
        if (dismissed.contains(name))
            continue;
        hasUnknownFiles_ = true;
        const std::optional<QStringList> games = store_->gamesAside(name);
        hasUnreadFiles_ = hasUnreadFiles_ || !games;
        lostGames_ << games.value_or(QStringList());
    }
    lostGames_.removeDuplicates();
    emit noticeChanged();
}

QString SessionKeeper::notice() const
{
    if (isDismissed_ || (!hasLosses_ && !hasUnknownFiles_))
        return {};
    if (hasLosses_)
        return tr("Deine letzten Partien ließen sich nicht ganz wiederherstellen. Solange die App nichts speichern kann, bleibt die alte Datei, wie sie ist. Schaffe freien Speicher.");
    if (!canOpenLost() && hasUnreadFiles_)
        return tr("Deine letzten Partien ließen sich nicht wiederherstellen, weil die Datei gerade nicht lesbar ist. Sie bleibt aufgehoben.");
    return canOpenLost() ? tr("Deine letzten Partien ließen sich nicht ganz wiederherstellen. Sie sind aufgehoben, und du kannst versuchen, sie zu öffnen.")
                         : tr("Deine letzten Partien ließen sich nicht wiederherstellen, weil die Datei beschädigt ist. Sie bleibt aufgehoben.");
}

void SessionKeeper::dismissNotice()
{
    isDismissed_ = true;
    // The message was not about the files that are aside.
    if (store_ && !hasLosses_)
        QSettings().setValue(kDismissedKey, store_->filesAside());
    emit noticeChanged();
}

QString SessionKeeper::gamesIn(const QStringList &files) const
{
    QStringList games;
    for (const QString &name : files)
        games << store_->gamesAside(name).value_or(QStringList());
    games.removeDuplicates();
    games.removeIf([](const QString &pgn) { return core::readPgn(pgn.toStdString()).games.empty(); });
    return games.join(QStringLiteral("\n\n"));
}

bool SessionKeeper::canRead(const QStringList &files) const
{
    return std::ranges::all_of(files, [this](const QString &name) { return store_->gamesAside(name).has_value(); });
}

bool SessionKeeper::deleteAside(const QStringList &files)
{
    if (!store_)
        return files.isEmpty();
    // The next file that is put aside may get one of these names again, and then needs its message.
    QSettings settings;
    const QStringList dismissed = settings.value(kDismissedKey).toStringList();
    const auto keepNames = [&](const QStringList &without) {
        QStringList kept = store_->filesAside();
        kept.removeIf([&](const QString &name) { return !dismissed.contains(name) || without.contains(name); });
        settings.setValue(kDismissedKey, kept);
        settings.sync();
    };
    keepNames(files); // Before, in case the app ends in between
    bool isGone = true;
    for (const QString &name : files)
        isGone = store_->deleteAside(name) && isGone;
    if (!isGone)
        keepNames({}); // The user knows about those that are still there.
    lookAside();
    return isGone;
}

bool SessionKeeper::store()
{
    if (!store_ || !makeRoom())
        return false;
    soon_.stop();
    StoredSession session{.games = session_->games(), .view = shownView_, .flipped = shownFlipped_};
    std::erase_if(session.games, [](const KeptGame &kept) { return (kept.isLive && !kept.game.isFinished()) || isEmpty(kept); });
    QByteArray content = SessionStore::write(session);
    if (!content.isEmpty() && content == stored_)
        return true;
    if (!store_->save(content))
        return false;
    stored_ = std::move(content);
    return true;
}
