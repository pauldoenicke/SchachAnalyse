// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/exchange/exchange.h"

#include <optional>

// Both sides of an exchange that nobody has to help, as with a server between the two apps.
class DirectExchange
{
public:
    class HostEnd : public connections::HostExchange
    {
    public:
        explicit HostEnd(DirectExchange &exchange) : m_exchange(exchange) { }

        void publish(const connections::Offer &offer, std::chrono::milliseconds) override
        {
            ++m_exchange.offers;
            m_exchange.m_offer = offer;
            m_exchange.passOffer();
        }
        void cancel() override { m_exchange.m_offer.reset(); }

    private:
        DirectExchange &m_exchange;
    };

    class GuestEnd : public connections::GuestExchange
    {
    public:
        explicit GuestEnd(DirectExchange &exchange) : m_exchange(exchange) { }

        void fetch(const QByteArray &secret) override
        {
            m_exchange.m_secret = secret;
            m_exchange.m_isFetching = true;
            m_exchange.passOffer();
        }
        void reply(const connections::Answer &answer) override { m_exchange.passAnswer(answer); }
        void cancel() override { m_exchange.m_isFetching = false; }

    private:
        DirectExchange &m_exchange;
    };

    HostEnd host{*this};
    GuestEnd guest{*this};
    int offers = 0;
    int answers = 0;
    bool works = true;

private:
    void passOffer()
    {
        QMetaObject::invokeMethod(&guest, [this] {
            if (works && m_offer && m_isFetching && m_offer != m_passed && isRightRoom()) {
                m_passed = m_offer;
                emit guest.offered(*m_offer);
            }
        }, Qt::QueuedConnection);
    }

    bool isRightRoom() const { return m_secret.isEmpty() || m_secret == m_offer->secret; }

    void passAnswer(const connections::Answer &answer)
    {
        QMetaObject::invokeMethod(&host, [this, answer] {
            if (!works || !m_offer || answer.offer != connections::offerId(*m_offer))
                return;
            ++answers;
            emit host.answered(answer);
        }, Qt::QueuedConnection);
    }

    std::optional<connections::Offer> m_offer;
    std::optional<connections::Offer> m_passed;
    QByteArray m_secret;
    bool m_isFetching = false;
};
