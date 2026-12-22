// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Usernames on Chess.com consist of ASCII letters, digits, hyphens and underscores.
bool isUsername(const QString &text);
