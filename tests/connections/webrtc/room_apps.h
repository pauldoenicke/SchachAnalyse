// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/local/local_connection.h"
#include "connections/pairing/guest_pairing.h"
#include "connections/pairing/host_pairing.h"
#include "connections/webrtc/create_link.h"
#include "room/access/secret.h"
#include "room/host/room_host.h"
#include "room/participant/participant.h"
#include "room/time/system_time.h"

#include <memory>

inline connections::WebRtcSettings localSettings()
{
    return {.stunHost = {}, .onlyAddress = QStringLiteral("127.0.0.1")};
}

// The app of the player who has created the room
struct HostApp
{
    explicit HostApp(connections::HostExchange &exchange)
        : pairing(connections::createWebRtcLink(connections::Side::Host, localSettings()), exchange, secret,
                  [this](std::unique_ptr<room::Connection> connection) { host->add(std::move(connection)); }),
          host(std::make_unique<room::RoomHost>(room::RoomTerms{room::ColorChoice::White}, secret, time)),
          player(connections::dialWithinApp([this](std::unique_ptr<room::Connection> connection) {
                     host->add(std::move(connection));
                 }),
                 {secret}, [] { return room::AppStatus{.analysisLocked = true}; }, time)
    {
        player.join(QStringLiteral("Anna"));
        pairing.invite();
    }

    room::SystemTime time;
    const QByteArray secret = room::createSecret();
    connections::HostPairing pairing;
    std::unique_ptr<room::RoomHost> host;
    room::Participant player;
};

struct GuestApp
{
    explicit GuestApp(connections::GuestExchange &exchange)
        : pairing(connections::createWebRtcLink(connections::Side::Guest, localSettings()), exchange)
    {
        QObject::connect(&pairing, &connections::GuestPairing::invited, &pairing, [this](const QByteArray &secret) {
            if (player)
                return;
            player = std::make_unique<room::Participant>([this] { return pairing.dial(); }, room::Access{secret},
                                                   [] { return room::AppStatus{.analysisLocked = true}; }, time);
            player->join(QStringLiteral("Ben"));
        });
        pairing.start();
    }

    room::SystemTime time;
    connections::GuestPairing pairing;
    std::unique_ptr<room::Participant> player;
};
