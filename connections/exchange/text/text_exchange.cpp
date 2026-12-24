// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/text_exchange.h"

#include "connections/exchange/text/text_envelope.h"
#include "room/access/secret.h"

namespace connections {

namespace {

// Signals must not be emitted from within the functions of the interface, and not after cancel().
template <typename Object, typename Function>
void later(Object *object, const int &run, Function function)
{
    QMetaObject::invokeMethod(object, [&run, expected = run, function] {
        if (run == expected)
            function();
    }, Qt::QueuedConnection);
}

} // namespace

TextHostExchange::TextHostExchange(QObject *parent) : HostExchange(parent)
{
    m_limit.setSingleShot(true);
    connect(&m_limit, &QTimer::timeout, this, [this] {
        m_offer.reset();
        emit failed(PairingProblem::Expired);
    });
}

void TextHostExchange::publish(const Offer &offer, std::chrono::milliseconds limit)
{
    cancel();
    m_offer = offer;
    m_expires = QDateTime::currentDateTimeUtc().addMSecs(limit.count());
    m_limit.start(limit);
    later(this, m_run, [this, text = writeText(offer, m_expires)] { emit invitationReady(text); });
}

void TextHostExchange::cancel()
{
    ++m_run;
    m_offer.reset();
    m_limit.stop();
}

std::optional<TextProblem> TextHostExchange::enterAnswer(const QString &text)
{
    const std::variant<TextContent<Answer>, TextProblem> result = readAnswerText(text);
    if (const TextProblem *problem = std::get_if<TextProblem>(&result))
        return *problem;
    // The timer stands still while the device sleeps.
    const bool isExpired = m_expires.isValid() && QDateTime::currentDateTimeUtc() >= m_expires;
    if (!m_offer || isExpired)
        return isExpired ? TextProblem::Expired : TextProblem::NotExpected;
    const Answer answer = std::get<TextContent<Answer>>(result).data;
    if (answer.offer != offerId(*m_offer))
        return TextProblem::OtherInvitation;
    cancel();
    later(this, m_run, [this, answer] { emit answered(answer); });
    return std::nullopt;
}

std::optional<TextProblem> TextGuestExchange::enterInvitation(const QString &text)
{
    const std::variant<TextContent<Offer>, TextProblem> result = readOfferText(text);
    if (const TextProblem *problem = std::get_if<TextProblem>(&result))
        return *problem;
    if (!m_isWaiting)
        return TextProblem::NotExpected;
    const auto &[offer, expires] = std::get<TextContent<Offer>>(result);
    if (!m_secret.isEmpty() && !room::isSameSecret(offer.secret, m_secret))
        return TextProblem::OtherRoom;
    m_secret = offer.secret;
    m_expires = expires;
    if (QDateTime::currentDateTimeUtc() >= expires)
        later(this, m_run, [this] { emit invitationSeemsExpired(); });
    later(this, m_run, [this, offer] { emit offered(offer); });
    return std::nullopt;
}

void TextGuestExchange::fetch(const QByteArray &secret)
{
    cancel();
    m_secret = secret;
    m_isWaiting = true;
}

void TextGuestExchange::reply(const Answer &answer)
{
    later(this, m_run, [this, text = writeText(answer, m_expires)] { emit answerReady(text); });
}

void TextGuestExchange::cancel()
{
    ++m_run;
    m_isWaiting = false;
}

} // namespace connections
