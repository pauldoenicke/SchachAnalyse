// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/session_keeper.h"

#include "game/game_session.h"

#include <QGuiApplication>
#include <QStandardPaths>

#include <chrono>
#include <utility>

using namespace std::chrono_literals;

namespace {

// Several changes that belong together are stored once.
constexpr auto kDelay = 500ms;
// Whatever makes the app crash does so before.
constexpr auto kStartTakes = 5s;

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
        if (std::optional<StoredSession> session = store_->load()) {
            session_->restore(std::move(session->games));
            view_ = session->view;
            flipped_ = session->flipped;
        }
    }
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

bool SessionKeeper::store()
{
    if (!store_)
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
