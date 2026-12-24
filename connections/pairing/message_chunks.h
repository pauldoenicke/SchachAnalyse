// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>

#include <optional>

// Messages of a room can be larger than what every browser receives at once. Chunks have a first byte that says whether
// more of the same message follows.
namespace connections {

QList<QByteArray> splitMessage(const QByteArray &message);

class MessageReader
{
public:
    explicit MessageReader(qsizetype largestMessage) : m_largest(largestMessage) { }

    // Chunks have to come in order. False if this one makes no sense or the message becomes too large, then nothing
    // after it does either.
    bool add(const QByteArray &chunk);
    // The message that the last chunk has completed
    std::optional<QByteArray> takeMessage();

private:
    qsizetype m_largest;
    QByteArray m_message;
    bool m_isComplete = false;
};

} // namespace connections
