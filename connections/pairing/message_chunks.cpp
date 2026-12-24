// SPDX-License-Identifier: GPL-3.0-or-later
#include "connections/pairing/message_chunks.h"

#include "connections/pairing/link.h"

#include <utility>

namespace connections {

namespace {

constexpr char kLast = 0;
constexpr char kMoreFollows = 1;
constexpr qsizetype kContentSize = kLargestLinkMessage - 1;

} // namespace

QList<QByteArray> splitMessage(const QByteArray &message)
{
    QList<QByteArray> chunks;
    qsizetype start = 0;
    for (; message.size() - start > kContentSize; start += kContentSize)
        chunks.append(QByteArray(1, kMoreFollows) + message.mid(start, kContentSize));
    chunks.append(QByteArray(1, kLast) + message.mid(start));
    return chunks;
}

bool MessageReader::add(const QByteArray &chunk)
{
    if (chunk.isEmpty() || chunk.size() - 1 > kContentSize || m_message.size() + chunk.size() - 1 > m_largest)
        return false;
    // Only the last chunk can be smaller, otherwise tiny ones would keep this side busy for nothing.
    if (chunk.front() != kLast && (chunk.front() != kMoreFollows || chunk.size() - 1 != kContentSize))
        return false;
    m_message.append(chunk.constData() + 1, chunk.size() - 1);
    m_isComplete = chunk.front() == kLast;
    return true;
}

std::optional<QByteArray> MessageReader::takeMessage()
{
    if (!std::exchange(m_isComplete, false))
        return std::nullopt;
    return std::exchange(m_message, {});
}

} // namespace connections
