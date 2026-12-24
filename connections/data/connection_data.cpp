// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/data/connection_data.h"

#include "room/access/secret.h"

#include <QCryptographicHash>
#include <QtEndian>

#include <algorithm>
#include <optional>

namespace connections {

namespace {

// First byte. The only one that has to stay the same in every version.
constexpr char kVersion = 1;

enum Type : char { OfferType = 1, AnswerType = 2 };
enum Form { Ipv4, Ipv6, LocalName };

constexpr qsizetype kFingerprintSize = 32;
constexpr qsizetype kOfferIdSize = 6;
constexpr qsizetype kSecretSize = 16; // instead of 32 digits

void writeText(QByteArray &bytes, const QByteArray &text)
{
    bytes.append(char(text.size())).append(text);
}

void writeCandidate(QByteArray &bytes, const Candidate &candidate)
{
    Form form = LocalName;
    QByteArray address;
    if (const QHostAddress *ip = std::get_if<QHostAddress>(&candidate.address)) {
        if (ip->protocol() == QAbstractSocket::IPv4Protocol) {
            form = Ipv4;
            const quint32 number = qToBigEndian(ip->toIPv4Address());
            address = QByteArray(reinterpret_cast<const char *>(&number), sizeof number);
        } else {
            form = Ipv6;
            const Q_IPV6ADDR number = ip->toIPv6Address();
            address = QByteArray(reinterpret_cast<const char *>(&number), sizeof number);
        }
    } else {
        address = std::get<QUuid>(candidate.address).toRfc4122();
    }
    const quint16 port = qToBigEndian(candidate.port);
    bytes.append(char(int(candidate.kind) | form << 2))
        .append(address)
        .append(reinterpret_cast<const char *>(&port), sizeof port);
}

void writePeer(QByteArray &bytes, const PeerDescription &peer)
{
    bytes.append(peer.fingerprint);
    writeText(bytes, peer.iceUser);
    writeText(bytes, peer.icePassword);
    bytes.append(char(peer.candidates.size()));
    for (const Candidate &candidate : peer.candidates)
        writeCandidate(bytes, candidate);
}

// Gives empty values once something is missing, and remembers that.
class Reader
{
public:
    explicit Reader(const QByteArray &bytes) : m_bytes(bytes) { }

    QByteArray bytes(qsizetype size)
    {
        m_isComplete = m_isComplete && size <= m_bytes.size() - m_position;
        if (!m_isComplete)
            return {};
        m_position += size;
        return m_bytes.mid(m_position - size, size);
    }
    int number()
    {
        const QByteArray byte = bytes(1);
        return byte.isEmpty() ? 0 : uchar(byte.front());
    }
    bool isAtEnd() const { return m_isComplete && m_position == m_bytes.size(); }

private:
    const QByteArray m_bytes;
    qsizetype m_position = 0;
    bool m_isComplete = true;
};

std::optional<Candidate> readCandidate(Reader &reader)
{
    const int type = reader.number();
    if (type >> 4 != 0 || (type & 3) > int(Candidate::Kind::Relayed))
        return std::nullopt;
    Candidate candidate{Candidate::Kind(type & 3), {}, 0};
    switch (type >> 2) {
    case Ipv4: {
        const QByteArray number = reader.bytes(4);
        if (!number.isEmpty())
            candidate.address = QHostAddress(qFromBigEndian<quint32>(number.constData()));
        break;
    }
    case Ipv6: {
        const QByteArray number = reader.bytes(16);
        if (!number.isEmpty())
            candidate.address = QHostAddress(reinterpret_cast<const quint8 *>(number.constData()));
        break;
    }
    case LocalName:
        candidate.address = QUuid::fromRfc4122(reader.bytes(16));
        break;
    default:
        return std::nullopt;
    }
    const QByteArray port = reader.bytes(2);
    if (!port.isEmpty())
        candidate.port = qFromBigEndian<quint16>(port.constData());
    return candidate;
}

std::optional<PeerDescription> readPeer(Reader &reader)
{
    PeerDescription peer;
    peer.fingerprint = reader.bytes(kFingerprintSize);
    peer.iceUser = reader.bytes(reader.number());
    peer.icePassword = reader.bytes(reader.number());
    const int count = reader.number();
    if (count > kMostCandidates)
        return std::nullopt;
    for (int i = 0; i < count; ++i) {
        const std::optional<Candidate> candidate = readCandidate(reader);
        if (!candidate)
            return std::nullopt;
        peer.candidates.append(*candidate);
    }
    return reader.isAtEnd() && isValid(peer) ? std::optional(peer) : std::nullopt;
}

std::optional<DataProblem> checkType(Reader &reader, Type expected)
{
    if (reader.number() != kVersion)
        return DataProblem::OtherVersion;
    const int type = reader.number();
    if (type == expected)
        return std::nullopt;
    if (type == OfferType)
        return DataProblem::OfferInsteadOfAnswer;
    return type == AnswerType ? DataProblem::AnswerInsteadOfOffer : DataProblem::Invalid;
}

} // namespace

QByteArray writeOffer(const Offer &offer)
{
    Q_ASSERT(room::isSecret(offer.secret) && isValid(offer.peer));
    QByteArray bytes(1, kVersion);
    bytes.append(char(OfferType)).append(QByteArray::fromHex(offer.secret));
    writePeer(bytes, offer.peer);
    return bytes;
}

QByteArray writeAnswer(const Answer &answer)
{
    Q_ASSERT(answer.offer.size() == kOfferIdSize && isValid(answer.peer));
    QByteArray bytes(1, kVersion);
    bytes.append(char(AnswerType)).append(answer.offer);
    writePeer(bytes, answer.peer);
    return bytes;
}

std::variant<Offer, DataProblem> readOffer(const QByteArray &bytes)
{
    Reader reader(bytes);
    if (const std::optional<DataProblem> problem = checkType(reader, OfferType))
        return *problem;
    const QByteArray secret = reader.bytes(kSecretSize).toHex();
    const std::optional<PeerDescription> peer = readPeer(reader);
    if (!peer)
        return DataProblem::Invalid;
    return Offer{secret, *peer};
}

std::variant<Answer, DataProblem> readAnswer(const QByteArray &bytes)
{
    Reader reader(bytes);
    if (const std::optional<DataProblem> problem = checkType(reader, AnswerType))
        return *problem;
    const QByteArray offer = reader.bytes(kOfferIdSize);
    const std::optional<PeerDescription> peer = readPeer(reader);
    if (!peer)
        return DataProblem::Invalid;
    return Answer{offer, *peer};
}

QByteArray offerId(const Offer &offer)
{
    return QCryptographicHash::hash(writeOffer(offer), QCryptographicHash::Sha256).first(kOfferIdSize);
}

} // namespace connections
