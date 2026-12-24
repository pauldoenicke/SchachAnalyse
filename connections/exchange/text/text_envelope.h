// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "connections/data/connection_data.h"
#include "connections/exchange/text/text_problem.h"

#include <QDateTime>
#include <QString>

#include <variant>

// Offers and answers as text to copy: a fixed word to find them by, the length, the end of their validity, the data and
// a checksum. Whatever is around the text or was inserted into it, such as line breaks, spaces or marks of a quotation,
// does not matter, as long as it contains no letters and digits.
namespace connections {

template <typename Data>
struct TextContent
{
    Data data;
    QDateTime expires;
};

QString writeText(const Offer &offer, const QDateTime &expires);
QString writeText(const Answer &answer, const QDateTime &expires);

// Does not check whether the text has expired.
std::variant<TextContent<Offer>, TextProblem> readOfferText(const QString &text);
std::variant<TextContent<Answer>, TextProblem> readAnswerText(const QString &text);

} // namespace connections
