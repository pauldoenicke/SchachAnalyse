// SPDX-License-Identifier: GPL-3.0-or-later
#include "friend/direct/direct_host.h"

#include "connections/exchange/text/text_envelope.h"
#include "connections/local/local_connection.h"
#include "friend/direct/connection_problem_text.h"
#include "friend/direct/privacy_text.h"
#include "room/access/secret.h"

DirectHost::DirectHost(const DirectRoomSettings &settings, const room::RoomTerms &terms, room::TimeSource &time)
    : secret_(room::createSecret()),
      pairing_(settings.createLink(connections::Side::Host), texts_, secret_,
               [this](std::unique_ptr<room::Connection> connection) { welcome(std::move(connection)); }, settings.limits),
      host_(terms, secret_, time),
      dial_(connections::dialWithinApp([self = QPointer(this)](std::unique_ptr<room::Connection> connection) {
          // The room may already be closed again.
          if (self)
              self->host_.add(std::move(connection));
      }))
{
    connect(&texts_, &connections::TextHostExchange::invitationReady, this, [this](const QString &text) {
        setInvitation(tr("Ich lade dich zu einer Schachpartie ein. Kopiere diese ganze Nachricht und füge sie in SchachAnalyse unter „Mit Freund“ ein:")
                      + QStringLiteral("\n\n") + text);
    });
    connect(&pairing_, &connections::HostPairing::failed, this, [this](connections::PairingProblem problem) {
        isAnswered_ = false;
        setInvitation({});
        emit failed(pairingProblemText(problem));
    });
}

DirectHost::~DirectHost()
{
    // The connection reports its end while the members are already gone.
    if (friend_)
        friend_->disconnect(this);
}

void DirectHost::start()
{
    QMetaObject::invokeMethod(this, [this] { emit found(secret_); }, Qt::QueuedConnection);
    pairing_.invite();
}

QList<RoomStep> DirectHost::steps(bool) const
{
    if (isConnected() || isAnswered_)
        return {};
    return {
        {RoomStep::PassOn, tr("Kopiere die Einladung und schicke sie deinem Freund, zum Beispiel mit einem Messenger."),
         tr("Einladung"), tr("Einladung kopieren")},
        {RoomStep::Read, tr("Dein Freund öffnet in SchachAnalyse „Mit Freund“, fügt sie ein und schickt dir seine Antwort.")},
        {RoomStep::Enter, tr("Füge seine Antwort hier ein. Dann verbinden sich eure Apps von selbst."),
         tr("Nachricht mit der Antwort hier einfügen")},
    };
}

QString DirectHost::hint() const
{
    return privacyText();
}

void DirectHost::renew()
{
    if (isConnected())
        return;
    isAnswered_ = false;
    setInvitation({});
    pairing_.invite();
}

QString DirectHost::enter(const QString &text)
{
    if (const std::optional<connections::TextProblem> problem = texts_.enterAnswer(text))
        return textProblemText(*problem, connections::Side::Host);
    isAnswered_ = true;
    setInvitation({}); // It is only for one guest.
    return {};
}

void DirectHost::welcome(std::unique_ptr<room::Connection> connection)
{
    // If the host drops it without a word, a new invitation follows, which announces the change as well.
    friend_ = connection.get();
    connect(friend_, &room::Connection::lost, this, [this, lost = connection.get()] {
        if (friend_ != lost)
            return;
        friend_.clear();
        emit changed();
    });
    host_.add(std::move(connection));
    setInvitation({});
}

void DirectHost::setInvitation(const QString &text)
{
    if (!text.isEmpty())
        isAnswered_ = false;
    invitation_ = text;
    expires_ = {};
    const auto content = connections::readOfferText(text);
    if (const auto *offer = std::get_if<connections::TextContent<connections::Offer>>(&content))
        expires_ = offer->expires;
    emit changed();
}
