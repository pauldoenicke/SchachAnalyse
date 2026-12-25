// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "friend/room_step.h"
#include "room/connection/connection.h"
#include "room/host/room_terms.h"
#include "room/time/time_source.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QUrl>

#include <functional>
#include <memory>

// The way into a room, as far as the players notice it. FriendGame and the user interface only know this interface, so
// it does not matter how two apps find each other and where the host runs. friend/direct/ is the first implementation:
// the players pass on two texts, and the host is in the app of the creator. A short code or a server can be another
// one, see docs/architecture.md.
//
// Deleting the object closes the connections and, for the creator, the room. No signal is emitted from within start(),
// enter() or renew(), except for changed().
class RoomWay : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // Begins. Call it once before everything else.
    virtual void start() = 0;

    // What the players have to do right now, in this order. Empty while the apps look for each other by themselves.
    // returns: there is a game already, and the friend or this player has to come back to it.
    virtual QList<RoomStep> steps(bool returns) const = 0;
    // Something to know about these steps, for example what the texts reveal. Empty if there is nothing
    virtual QString hint() const { return {}; }

    // What the player has to pass on to the friend, for example an invitation. Empty while there is nothing.
    virtual QString outgoing() const = 0;
    virtual QDateTime expires() const = 0; // of outgoing()
    // What the player should know about it. Empty most of the time
    virtual QString notice() const { return {}; }
    // Whether enter() makes sense now: the friend has to send something back, or the player waits for an invitation.
    virtual bool expectsText() const = 0;
    // What the friend has sent. Returns why it is of no use and what to do, empty if everything is fine.
    virtual QString enter(const QString &text) = 0;
    // Whether renew() can make a new outgoing() for the friend. Only for the creator, and only without a connection.
    virtual bool canRenew() const { return false; }
    virtual void renew() { }

    // Whether the apps are connected right now
    virtual bool isConnected() const = 0;
    // For the participant in this app, after found(). Can be called again after every loss.
    virtual std::unique_ptr<room::Connection> dial() = 0;
    // The app was stopped for a while, as phones do in the background, and runs again.
    virtual void wakeUp() { }

signals:
    void changed();
    // The room is known, and the secret opens its door. Comes again with every further invitation to the same room.
    void found(const QByteArray &secret);
    // Says why there is no connection and what to do. The creator can go on with renew() if there is one, a guest with enter().
    void failed(const QString &problem);
};

// Makes the ways into a room. The tests replace it.
struct RoomWays
{
    // For the player who creates a room
    std::function<std::unique_ptr<RoomWay>(const room::RoomTerms &terms, room::TimeSource &time)> create;
    // For the friend. With a secret, only the way back to this room. Otherwise the first invitation decides.
    std::function<std::unique_ptr<RoomWay>(const QByteArray &secret, room::TimeSource &time)> join;
    // What to enter in the lobby to get into the room of a friend, for example the name of a text or a code
    std::function<QString()> invitationLabel;
    // A component of QML with the settings of this way and a function reset(). Empty if it has none.
    QUrl settings;
    // Whether a text that was pasted or dropped is meant for a room, and not a game to load
    std::function<bool(const QString &text)> recognizes;
    std::shared_ptr<room::TimeSource> time;
};
