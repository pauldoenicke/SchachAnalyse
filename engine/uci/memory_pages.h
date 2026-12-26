// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Size of the memory pages of this device, 4 KB or, on newer Android devices, 16 KB
qint64 memoryPageSize();

// Whether a program for Linux or Android is aligned to such pages. Otherwise the system refuses to start it. Also true
// for whatever cannot be read, because then this is not the reason.
bool fitsMemoryPages(const QString &program, qint64 pageSize = memoryPageSize());
