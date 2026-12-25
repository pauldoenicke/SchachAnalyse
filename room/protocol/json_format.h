// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "room/protocol/message.h"

// Messages as JSON objects with the field "type". Reading is strict: whatever is too long, incomplete, out of range or
// unknown makes the whole message invalid. Whether a message makes sense at the moment is not checked here.
namespace room {

// Largest messages in bytes. A room state contains at most the longest possible game, the largest message of a player
// is one with evaluations for a presentation.
inline constexpr qsizetype kLargestPlayerMessage = 96 * 1024;
inline constexpr qsizetype kLargestHostMessage = 512 * 1024;

QByteArray writePlayerMessage(const PlayerMessage &message);
QByteArray writeHostMessage(const HostMessage &message);

// Broken parts of the fair play checks are no reason to end a connection. They give an answer or question without a
// nonce.
std::optional<PlayerMessage> readPlayerMessage(const QByteArray &bytes);
std::optional<HostMessage> readHostMessage(const QByteArray &bytes);

} // namespace room
