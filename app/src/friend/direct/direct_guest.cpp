// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/direct_guest.h"

#include "connections/exchange/text/text_envelope.h"
#include "friend/direct/connection_problem_text.h"
#include "friend/direct/privacy_text.h"

using connections::TextProblem;

DirectGuest::DirectGuest(const DirectRoomSettings &settings, const QByteArray &secret)
    : secret_(secret), pairing_(settings.createLink(connections::Side::Guest), texts_, settings.limits)
{
    connect(&texts_, &connections::TextGuestExchange::answerReady, this, [this](const QString &text) {
        answer_ = tr("Hier ist meine Antwort auf deine Einladung. Kopiere diese ganze Nachricht und füge sie in SchachAnalyse in deinem Raum ein:")
            + QStringLiteral("\n\n") + text;
        emit changed();
    });
    connect(&texts_, &connections::TextGuestExchange::invitationSeemsExpired, this, [this] {
        notice_ = tr("Nach der Uhr dieses Geräts ist die Einladung schon abgelaufen. Klappt es nicht, bitte deinen Freund um eine neue.");
        emit changed();
    });
    connect(&pairing_, &connections::GuestPairing::invited, this, [this](const QByteArray &invitedTo) {
        secret_ = invitedTo;
        emit found(secret_);
    });
    connect(&pairing_, &connections::GuestPairing::failed, this, [this](connections::PairingProblem problem) {
        answer_.clear();
        emit failed(pairingProblemText(problem));
    });
}

DirectGuest::~DirectGuest()
{
    // The connection reports its end while the members are already gone.
    if (connection_)
        connection_->disconnect(this);
}

void DirectGuest::start()
{
    pairing_.start(secret_);
}

QList<RoomStep> DirectGuest::steps(bool returns) const
{
    if (isConnected_)
        return {};
    if (returns && answer_.isEmpty()) {
        return {
            {RoomStep::Read, tr("Dein Freund findet in seinem Raum eine neue Einladung. Bitte ihn, sie dir zu schicken.")},
            {RoomStep::Enter, tr("Füge sie hier ein."), tr("Nachricht mit der neuen Einladung hier einfügen")},
            {RoomStep::Read, tr("Schicke ihm die Antwort, die du dann siehst.")},
        };
    }
    QList<RoomStep> steps{
        {RoomStep::PassOn, tr("Kopiere deine Antwort und schicke sie deinem Freund zurück."), tr("Antwort"), tr("Antwort kopieren")},
        {RoomStep::Read, tr("Dein Freund fügt sie in seinem Raum ein. Dann verbinden sich eure Apps von selbst.")},
    };
    if (!returns)
        steps << RoomStep{RoomStep::Read, tr("Hier siehst du dann, was für ein Raum es ist, und kannst beitreten.")};
    steps << RoomStep{RoomStep::Enter, tr("Nur wenn dir dein Freund inzwischen eine neuere Einladung geschickt hat, füge sie hier ein."),
                      tr("Nachricht mit der Einladung hier einfügen")};
    return steps;
}

QString DirectGuest::hint() const
{
    return privacyText();
}

QString DirectGuest::enter(const QString &text)
{
    std::optional<TextProblem> problem = texts_.enterInvitation(text);
    // In the short pause between two attempts, nobody listens, but the player cannot know that.
    if (problem == TextProblem::NotExpected && !isConnected_) {
        texts_.fetch(secret_);
        problem = texts_.enterInvitation(text);
    }
    if (problem)
        return textProblemText(*problem, connections::Side::Guest);
    const auto offer = connections::readOfferText(text);
    expires_ = std::get<connections::TextContent<connections::Offer>>(offer).expires;
    answer_.clear();
    notice_.clear();
    return {};
}

std::unique_ptr<room::Connection> DirectGuest::dial()
{
    std::unique_ptr<room::Connection> connection = pairing_.dial();
    connection_ = connection.get();
    setConnected(false);
    connect(connection_, &room::Connection::opened, this, [this] { setConnected(true); });
    connect(connection_, &room::Connection::lost, this, [this, lost = connection.get()] {
        if (connection_ == lost)
            setConnected(false);
    });
    return connection;
}

void DirectGuest::setConnected(bool connected)
{
    if (connected == isConnected_)
        return;
    isConnected_ = connected;
    // They have done their work, or belong to a connection that is gone.
    answer_.clear();
    notice_.clear();
    emit changed();
}
