// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/exchange/text/text_envelope.h"

#include "connections/exchange/text/base62.h"

#include <QCryptographicHash>
#include <QTimeZone>
#include <QtEndian>

#include <algorithm>
#include <optional>

namespace connections {

namespace {

constexpr QByteArrayView kMark = "ChessRoom";
constexpr qsizetype kLengthDigits = 2;
constexpr qsizetype kChecksumSize = 4;
constexpr qsizetype kTimeSize = 4;
// Nobody pastes more by intention. Every mark costs time.
constexpr qsizetype kLongestInput = 100'000;
constexpr int kMostMarks = 20;

QByteArray checksum(const QByteArray &content)
{
    return QCryptographicHash::hash(content, QCryptographicHash::Sha256).first(kChecksumSize);
}

QString writeEnvelope(const QByteArray &data, const QDateTime &expires)
{
    const quint32 time = qToBigEndian(quint32(expires.toSecsSinceEpoch()));
    const QByteArray content = QByteArray(reinterpret_cast<const char *>(&time), sizeof time) + data;
    const QByteArray text = toBase62(content + checksum(content));
    Q_ASSERT(text.size() < 62 * 62);
    // One byte always becomes two characters.
    const QByteArray length = toBase62(QByteArray(1, char(text.size() / 62))).last(1)
        + toBase62(QByteArray(1, char(text.size() % 62))).last(1);
    return QString::fromLatin1(kMark.toByteArray() + length + text);
}

struct Envelope
{
    QByteArray data;
    QDateTime expires;
};

// characters begins behind the mark.
std::variant<Envelope, TextProblem> openEnvelope(QByteArrayView characters)
{
    if (characters.size() < kLengthDigits)
        return TextProblem::Incomplete;
    const qsizetype length = base62Digit(characters[0]) * 62 + base62Digit(characters[1]);
    if (characters.size() < kLengthDigits + length)
        return TextProblem::Incomplete;
    const std::optional<QByteArray> bytes = fromBase62(characters.sliced(kLengthDigits, length).toByteArray());
    if (!bytes || bytes->size() < kTimeSize + kChecksumSize)
        return TextProblem::Damaged;
    const QByteArray content = bytes->chopped(kChecksumSize);
    if (checksum(content) != bytes->last(kChecksumSize))
        return TextProblem::Damaged;
    return Envelope{content.sliced(kTimeSize),
                    QDateTime::fromSecsSinceEpoch(qFromBigEndian<quint32>(content.constData()), QTimeZone::UTC)};
}

TextProblem problemOf(DataProblem problem)
{
    switch (problem) {
    case DataProblem::OtherVersion: return TextProblem::OtherVersion;
    case DataProblem::OfferInsteadOfAnswer: return TextProblem::InvitationInsteadOfAnswer;
    case DataProblem::AnswerInsteadOfOffer: return TextProblem::AnswerInsteadOfInvitation;
    case DataProblem::Invalid: return TextProblem::Damaged;
    }
    return TextProblem::Damaged;
}

// The text may contain several, for example because an answer quotes the invitation. The first suitable one counts.
template <typename Data>
std::variant<TextContent<Data>, TextProblem> readText(const QString &text,
                                                      std::variant<Data, DataProblem> (*read)(const QByteArray &))
{
    if (text.size() > kLongestInput)
        return TextProblem::NothingFound;
    QByteArray characters = text.toLatin1();
    characters.removeIf([](char c) { return base62Digit(c) < 0; });

    std::optional<TextProblem> problem;
    qsizetype mark = characters.indexOf(kMark);
    for (int i = 0; i < kMostMarks && mark >= 0; ++i, mark = characters.indexOf(kMark, mark + 1)) {
        const std::variant<Envelope, TextProblem> result
            = openEnvelope(QByteArrayView(characters).sliced(mark + kMark.size()));
        if (const Envelope *envelope = std::get_if<Envelope>(&result)) {
            const std::variant<Data, DataProblem> data = read(envelope->data);
            if (const Data *content = std::get_if<Data>(&data))
                return TextContent<Data>{*content, envelope->expires};
            problem = problem.value_or(problemOf(std::get<DataProblem>(data)));
        } else {
            problem = problem.value_or(std::get<TextProblem>(result));
        }
    }
    return problem.value_or(TextProblem::NothingFound);
}

} // namespace

QString writeText(const Offer &offer, const QDateTime &expires)
{
    return writeEnvelope(writeOffer(offer), expires);
}

QString writeText(const Answer &answer, const QDateTime &expires)
{
    return writeEnvelope(writeAnswer(answer), expires);
}

std::variant<TextContent<Offer>, TextProblem> readOfferText(const QString &text)
{
    return readText<Offer>(text, &readOffer);
}

std::variant<TextContent<Answer>, TextProblem> readAnswerText(const QString &text)
{
    return readText<Answer>(text, &readAnswer);
}

} // namespace connections
