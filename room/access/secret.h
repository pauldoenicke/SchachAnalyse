// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

namespace room {

// Random text of 128 bits from the secure source of the system. For the invitation to a room, for the way back to a
// seat, and for questions that must not be answered twice.
QByteArray createSecret();

// Only the form: does it look like a result of createSecret()? Tells an incomplete invitation from a wrong one.
bool isSecret(const QByteArray &text);

// Takes the same time wherever the difference is, so that nobody can guess a secret piece by piece.
bool isSameSecret(const QByteArray &a, const QByteArray &b);

} // namespace room
