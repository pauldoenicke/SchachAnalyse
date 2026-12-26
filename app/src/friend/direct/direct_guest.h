// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/exchange/text/text_exchange.h"
#include "connections/pairing/guest_pairing.h"
#include "friend/direct/direct_rooms.h"
#include "friend/room_way.h"

// The app of the friend: takes an invitation, makes the text that answers it, and connects with the host.
class DirectGuest : public RoomWay
{
    Q_OBJECT

public:
    // With a secret, only invitations to this room count.
    DirectGuest(const DirectRoomSettings &settings, const QByteArray &secret);
    ~DirectGuest() override;

    void start() override;
    QList<RoomStep> steps(bool returns) const override;
    QString hint() const override;
    QString outgoing() const override { return answer_; }
    QDateTime expires() const override { return expires_; }
    QString notice() const override { return notice_; }
    bool expectsText() const override { return !isConnected(); }
    QString enter(const QString &text) override;
    bool isConnected() const override { return isConnected_; }
    void wakeUp() override { pairing_.wakeUp(); }
    std::unique_ptr<room::Connection> dial() override;

private:
    void setConnected(bool connected);

    QByteArray secret_; // of the room, once it is known
    connections::TextGuestExchange texts_;
    connections::GuestPairing pairing_;
    bool isConnected_ = false;
    QPointer<room::Connection> connection_; // the last one, belongs to the participant
    QString answer_;
    QString notice_;
    QDateTime expires_;
};
