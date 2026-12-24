// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Deletes a file, or a folder with everything in it. Links, also those of Windows to folders, are only deleted
// themselves: what they lead to belongs to somebody else. QDir::removeRecursively() follows the path that it is given.
bool removeWithoutFollowing(const QString &path);
