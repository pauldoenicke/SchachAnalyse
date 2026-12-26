// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notation/uci.h"
#include "room/access/secret.h"
#include "room/host/room_host.h"
#include "room/participant/participant.h"
#include "tests/room/memory_connection.h"

#include <QTest>

// An app with its participant. The lock of the app follows the participant, as it does in the real one.
class Player
{
public:
    Player(SimulatedTime &time, room::TimeSource &device, std::unique_ptr<room::RoomHost> &host, QByteArray secret)
        : m_time(time), m_device(device), m_host(host), m_access{std::move(secret)}
    {
    }

    // Starts the app, for the first time or again.
    void start()
    {
        participant.reset();
        app = {};
        participant = std::make_unique<room::Participant>(
            [this] { return dial(); }, m_access, [this] { return app; }, m_device);
        const auto update = [this] {
            app.analysisLocked = participant->isPlaying() && !cheats;
            m_access.token = participant->isPlaying() ? participant->access().token : QByteArray();
        };
        update();
        QObject::connect(participant.get(), &room::Participant::changed, participant.get(), update);
    }

    void join(const QString &name)
    {
        start();
        participant->join(name);
    }

    bool move(const char *uci)
    {
        const std::optional<core::Move> move = core::readUci(room::lastPosition(game()), uci);
        return move && participant->move(*move);
    }

    const core::Game &game() const { return participant->game()->game(); }
    core::Color color() const { return participant->game()->ownColor(); }
    std::optional<room::GameEnd> end() const { return participant->game()->end(); }
    room::milliseconds clock(core::Color color) const
    {
        return participant->clock()->at(static_cast<std::size_t>(color));
    }
    room::Participant::State state() const { return participant->state(); }

    std::unique_ptr<room::Participant> participant;
    std::shared_ptr<MemoryLine> line; // the newest one
    QPointer<room::Connection> hostEnd; // of it, belongs to the host
    room::milliseconds delay{0};
    bool reachesHost = true;
    int dials = 0;
    room::AppStatus app;
    bool cheats = false; // keeps the analysis on

private:
    std::unique_ptr<room::Connection> dial()
    {
        ++dials;
        line = std::make_shared<MemoryLine>(m_time, delay);
        std::unique_ptr<room::Connection> connection = line->createEnd(0);
        if (reachesHost) {
            line->open(0, [this, line = std::weak_ptr(line)] {
                if (!m_host)
                    return;
                std::unique_ptr<room::Connection> end = line.lock()->createEnd(1);
                hostEnd = end.get();
                m_host->add(std::move(end));
            });
        } else {
            line->cut();
        }
        return connection;
    }

    SimulatedTime &m_time;
    room::TimeSource &m_device;
    std::unique_ptr<room::RoomHost> &m_host;
    room::Access m_access;
};

// A room with two apps. The first player has White and shares the device with the host.
class TestRoom
{
public:
    explicit TestRoom(const std::optional<room::TimeControl> &control = std::nullopt, bool checks = true)
        : host(std::make_unique<room::RoomHost>(
              room::RoomTerms{room::ColorChoice::White, control, checks}, secret, hostDevice)),
          white(time, hostDevice, host, secret), black(time, guestDevice, host, secret)
    {
    }

    // Lets everything arrive that is on its way.
    void settle() { time.advance(white.delay + black.delay); }

    void begin()
    {
        white.join(QStringLiteral("Anna"));
        time.advance(4 * white.delay);
        black.join(QStringLiteral("Ben"));
        time.advance(4 * black.delay);
        settle();
        if (!white.participant->game() || !black.participant->game())
            qFatal("The game did not begin");
    }

    Player &toMove() { return room::lastPosition(white.game()).sideToMove() == white.color() ? white : black; }

    // Every move takes the given time.
    void play(std::initializer_list<const char *> moves, room::milliseconds each = {})
    {
        for (const char *uci : moves) {
            time.advance(each);
            if (!toMove().move(uci))
                qFatal("Impossible move in test: %s", uci);
            settle();
        }
    }

    // The connection to the guest breaks and can be made again afterwards.
    void hostSleeps(room::milliseconds duration)
    {
        hostDevice.fallAsleep();
        white.line->freeze();
        black.line->freeze();
        black.reachesHost = false;
        time.advance(duration);
        hostDevice.wakeUp();
        white.line->thaw();
        black.line->cut();
        black.reachesHost = true;
    }

    SimulatedTime time;
    Device hostDevice{time};
    Device guestDevice{time};
    const QByteArray secret = room::createSecret();
    std::unique_ptr<room::RoomHost> host;
    Player white;
    Player black;
};
