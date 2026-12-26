// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/direct_rooms.h"

#include "connections/exchange/text/text_envelope.h"
#include "connections/webrtc/create_link.h"
#include "friend/direct/direct_guest.h"
#include "friend/direct/direct_host.h"
#include "friend/direct/local_network.h"
#include "friend/direct/stun_setting.h"
#include "room/time/system_time.h"

#include <QCoreApplication>

RoomWays directRooms(const DirectRoomSettings &settings)
{
    return {
        .create = [settings](const room::RoomTerms &terms, room::TimeSource &time) {
            return std::make_unique<DirectHost>(settings, terms, time);
        },
        .join = [settings](const QByteArray &secret, room::TimeSource &) {
            return std::make_unique<DirectGuest>(settings, secret);
        },
        .invitationLabel = [] { return QCoreApplication::translate("DirectRooms", "Nachricht mit der Einladung hier einfügen"); },
        .settings = QUrl(QStringLiteral("qrc:/qt/qml/OwlMate/qml/friend/DirectSettings.qml")),
        .recognizes = [](const QString &text) {
            const auto offer = connections::readOfferText(text);
            const auto *problem = std::get_if<connections::TextProblem>(&offer);
            return !problem || *problem != connections::TextProblem::NothingFound;
        },
        .time = std::make_shared<room::SystemTime>(),
    };
}

RoomWays directRooms()
{
    return directRooms({.createLink = [](connections::Side side) {
        askForLocalNetwork(); // Only now does the user see what it is for.
        return connections::createWebRtcLink(side, StunSetting::stored());
    }});
}
