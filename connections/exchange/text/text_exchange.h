// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/exchange/exchange.h"
#include "connections/exchange/text/text_problem.h"

#include <QDateTime>
#include <QTimer>

#include <optional>

// The players pass on the data themselves: the host sends the guest an invitation, the guest sends an answer back.
// Works without any server, also in a network without internet.
namespace connections {

class TextHostExchange : public HostExchange
{
    Q_OBJECT

public:
    explicit TextHostExchange(QObject *parent = nullptr);

    // After a problem, the invitation stays valid and another text can be entered.
    std::optional<TextProblem> enterAnswer(const QString &text);

    void publish(const Offer &offer, std::chrono::milliseconds limit) override;
    void cancel() override;

signals:
    // Every new invitation replaces the one before.
    void invitationReady(const QString &text);

private:
    std::optional<Offer> m_offer; // as long as it waits for an answer
    int m_run = 0; // Signals of an earlier one are not emitted any more.
    QDateTime m_expires;
    QTimer m_limit;
};

class TextGuestExchange : public GuestExchange
{
    Q_OBJECT

public:
    using GuestExchange::GuestExchange;

    // Another invitation of the same room can be entered at any time, as long as there is no connection. For another
    // room, the guest needs a new pairing and a new exchange.
    std::optional<TextProblem> enterInvitation(const QString &text);

    void fetch(const QByteArray &secret) override;
    void reply(const Answer &answer) override;
    void cancel() override;

signals:
    void answerReady(const QString &text);
    // Only a hint, because the clock of this device may be wrong. The invitation is used anyway.
    void invitationSeemsExpired();

private:
    bool m_isWaiting = false;
    QByteArray m_secret; // of the room, once it is known
    int m_run = 0;
    QDateTime m_expires;
};

} // namespace connections
