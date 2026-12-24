// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/direct_guest.h"

#include "connections/exchange/text/text_envelope.h"
#include "friend/direct/connection_problem_text.h"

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
