// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/exchange/text/text_exchange.h"
#include "connections/pairing/host_pairing.h"
#include "friend/direct/direct_rooms.h"
#include "friend/room_way.h"
#include "room/host/room_host.h"

// The app of the creator: the host of the room, the connection to the friend, and the text that invites him.
class DirectHost : public RoomWay
{
    Q_OBJECT

public:
    DirectHost(const DirectRoomSettings &settings, const room::RoomTerms &terms, room::TimeSource &time);
    ~DirectHost() override;

    void start() override;
    QList<RoomStep> steps(bool returns) const override;
    QString hint() const override;
    QString outgoing() const override { return invitation_; }
    QDateTime expires() const override { return expires_; }
    bool expectsText() const override { return !invitation_.isEmpty(); }
    QString enter(const QString &text) override;
    bool canRenew() const override { return true; }
    void renew() override;
    bool isConnected() const override { return !friend_.isNull(); }
    void wakeUp() override { pairing_.wakeUp(); }
    std::unique_ptr<room::Connection> dial() override { return dial_(); }

private:
    void welcome(std::unique_ptr<room::Connection> connection);
    void setInvitation(const QString &text);

    // Destroyed from the last to the first one: The host still tells the friend that the room is closed.
    const QByteArray secret_;
    connections::TextHostExchange texts_;
    connections::HostPairing pairing_;
    room::RoomHost host_;
    room::Dial dial_; // for the player in this app
    QPointer<room::Connection> friend_; // belongs to the host
    QString invitation_;
    bool isAnswered_ = false; // The apps are looking for each other.
    QDateTime expires_;
};
