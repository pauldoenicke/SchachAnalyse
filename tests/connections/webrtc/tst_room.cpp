// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/text_exchange.h"
#include "connections/local/local_connection.h"
#include "connections/pairing/guest_pairing.h"
#include "connections/pairing/host_pairing.h"
#include "connections/webrtc/create_link.h"
#include "core/notation/uci.h"
#include "room/access/secret.h"
#include "room/host/room_host.h"
#include "room/participant/participant.h"
#include "room/time/system_time.h"
#include "tests/connections/direct_exchange.h"

#include <QSignalSpy>
#include <QTest>

using namespace connections;
using namespace std::chrono_literals;
using room::Participant;

namespace {

WebRtcSettings localSettings()
{
    return {.stunHost = {}, .onlyAddress = QStringLiteral("127.0.0.1")};
}

// The app of the player who has created the room
struct HostApp
{
    explicit HostApp(HostExchange &exchange)
        : pairing(createWebRtcLink(Side::Host, localSettings()), exchange, secret,
                  [this](std::unique_ptr<room::Connection> connection) { host->add(std::move(connection)); }),
          host(std::make_unique<room::RoomHost>(room::RoomTerms{room::ColorChoice::White}, secret, time)),
          player(dialWithinApp([this](std::unique_ptr<room::Connection> connection) {
                     host->add(std::move(connection));
                 }),
                 {secret}, [] { return room::AppStatus{.analysisLocked = true}; }, time)
    {
        player.join(QStringLiteral("Anna"));
        pairing.invite();
    }

    room::SystemTime time;
    const QByteArray secret = room::createSecret();
    HostPairing pairing;
    std::unique_ptr<room::RoomHost> host;
    Participant player;
};

struct GuestApp
{
    explicit GuestApp(GuestExchange &exchange)
        : pairing(createWebRtcLink(Side::Guest, localSettings()), exchange)
    {
        QObject::connect(&pairing, &GuestPairing::invited, &pairing, [this](const QByteArray &secret) {
            if (player)
                return;
            player = std::make_unique<Participant>([this] { return pairing.dial(); }, room::Access{secret},
                                                   [] { return room::AppStatus{.analysisLocked = true}; }, time);
            player->join(QStringLiteral("Ben"));
        });
        pairing.start();
    }

    room::SystemTime time;
    GuestPairing pairing;
    std::unique_ptr<Participant> player;
};

bool isPlaying(const Participant &player)
{
    return player.state() == Participant::State::Joined && player.game();
}

// Both have to know about every move before the next one.
void play(Participant &white, Participant &black, std::initializer_list<const char *> moves)
{
    for (const char *uci : moves) {
        const std::size_t moves = white.game()->confirmedGame().mainLine().size();
        const core::Position &position = room::lastPosition(white.game()->game());
        const std::optional<core::Move> move = core::readUci(position, uci);
        QVERIFY(move);
        QVERIFY((position.sideToMove() == core::Color::White ? white : black).move(*move));
        QTRY_COMPARE_WITH_TIMEOUT(white.game()->confirmedGame().mainLine().size(), moves + 1, 10s);
        QTRY_COMPARE_WITH_TIMEOUT(black.game()->confirmedGame().mainLine().size(), moves + 1, 10s);
    }
}

} // namespace

class TestRoom : public QObject
{
    Q_OBJECT

private slots:
    void wholeGameWithTexts()
    {
        TextHostExchange hostTexts;
        TextGuestExchange guestTexts;
        QSignalSpy invitation(&hostTexts, &TextHostExchange::invitationReady);
        QSignalSpy answer(&guestTexts, &TextGuestExchange::answerReady);
        HostApp host(hostTexts);
        GuestApp guest(guestTexts);
        QTRY_COMPARE_WITH_TIMEOUT(invitation.size(), 1, 10s);
        QCOMPARE(guestTexts.enterInvitation(invitation[0][0].toString()), std::nullopt);
        QTRY_COMPARE_WITH_TIMEOUT(answer.size(), 1, 10s);
        QCOMPARE(hostTexts.enterAnswer(answer[0][0].toString()), std::nullopt);
        QTRY_VERIFY_WITH_TIMEOUT(isPlaying(host.player) && guest.player && isPlaying(*guest.player), 30s);

        // Légal, Paris 1750
        play(host.player, *guest.player,
             {"e2e4", "e7e5", "f1c4", "d7d6", "g1f3", "c8g4", "b1c3", "g7g6", "f3e5", "g4d1", "c4f7", "e8e7", "c3d5"});
        for (const Participant *player : {&host.player, guest.player.get()}) {
            QTRY_VERIFY(player->game()->end());
            QVERIFY(!player->isPlaying());
            QTRY_VERIFY(player->fairPlayReport());
        }
        QCOMPARE(guest.player->game()->game().result(), core::Result::WhiteWins);

        host.host.reset();
        QTRY_COMPARE_WITH_TIMEOUT(guest.player->state(), Participant::State::Closed, 20s);
        QCOMPARE(guest.player->problem(), room::RoomProblem::RoomClosed);
    }

    // By mistake, or because a stranger has sent it
    void invitationOfAnotherRoomDoesNotEndTheGame()
    {
        TextHostExchange hostTexts;
        TextHostExchange strangerTexts;
        TextGuestExchange guestTexts;
        QSignalSpy invitation(&hostTexts, &TextHostExchange::invitationReady);
        QSignalSpy otherInvitation(&strangerTexts, &TextHostExchange::invitationReady);
        QSignalSpy answer(&guestTexts, &TextGuestExchange::answerReady);
        HostApp host(hostTexts);
        HostApp stranger(strangerTexts);
        GuestApp guest(guestTexts);
        QTRY_VERIFY_WITH_TIMEOUT(!invitation.isEmpty() && !otherInvitation.isEmpty(), 10s);
        QCOMPARE(guestTexts.enterInvitation(invitation[0][0].toString()), std::nullopt);
        QTRY_COMPARE_WITH_TIMEOUT(answer.size(), 1, 10s);
        QCOMPARE(hostTexts.enterAnswer(answer[0][0].toString()), std::nullopt);
        QTRY_VERIFY_WITH_TIMEOUT(isPlaying(host.player) && guest.player && isPlaying(*guest.player), 30s);

        host.pairing.invite();
        QTRY_VERIFY_WITH_TIMEOUT(guest.player->state() == Participant::State::Interrupted, 20s);
        // Until the guest waits for a new text
        std::optional<TextProblem> problem;
        QTRY_VERIFY_WITH_TIMEOUT((problem = guestTexts.enterInvitation(otherInvitation[0][0].toString()))
                                     != TextProblem::NotExpected || isPlaying(*guest.player), 20s);
        QVERIFY(problem == TextProblem::OtherRoom || problem == TextProblem::NotExpected);
        QTRY_VERIFY_WITH_TIMEOUT(isPlaying(*guest.player), 60s);
        QCOMPARE(answer.size(), 1);
        play(host.player, *guest.player, {"e2e4", "e7e5"});
    }

    void gameGoesOnAfterALoss_data()
    {
        QTest::addColumn<bool>("exchangeWorks");
        QTest::newRow("with known data") << false;
        QTest::newRow("with an exchange that needs no player") << true;
    }

    void gameGoesOnAfterALoss()
    {
        QFETCH(bool, exchangeWorks);
        DirectExchange exchange;
        HostApp host(exchange.host);
        GuestApp guest(exchange.guest);
        QTRY_VERIFY_WITH_TIMEOUT(isPlaying(host.player) && guest.player && isPlaying(*guest.player), 30s);
        play(host.player, *guest.player, {"e2e4", "e7e5"});

        exchange.works = exchangeWorks;
        const int offers = exchange.offers;
        // As after a long silence: the host gives up the connection.
        host.pairing.invite();
        QTRY_VERIFY_WITH_TIMEOUT(guest.player->state() == Participant::State::Interrupted, 20s);
        QVERIFY(guest.player->isPlaying());
        QTRY_VERIFY_WITH_TIMEOUT(isPlaying(*guest.player), 60s);
        QVERIFY(exchange.offers > offers);
        play(host.player, *guest.player, {"g1f3", "b8c6"});
    }
};

QTEST_GUILESS_MAIN(TestRoom)
#include "tst_room.moc"
