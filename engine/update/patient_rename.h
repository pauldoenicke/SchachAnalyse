// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

#include <functional>

class QObject;

// Renames a folder. Windows refuses that as long as a program in it runs or a virus scanner reads it, so it is tried
// again for a few seconds. The callback never runs before this returns, and not at all once the context is deleted.
void renamePatiently(const QString &from, const QString &to, QObject *context, std::function<void(bool done)> callback);
