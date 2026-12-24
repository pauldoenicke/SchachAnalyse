// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QByteArray>

namespace room {

// Equal only if both sides have the same nonce, version of the protocol, starting position and first moves. With a
// new nonce every time, an old digest is of no use.
QByteArray gameDigest(const QByteArray &nonce, const core::Game &game, int moves);

} // namespace room
