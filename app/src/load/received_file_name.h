// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Name of a file as another app states it, fit to be shown and to be suggested when saving. It can be anything, so only
// its last part and visible characters stay. Empty if nothing is left.
QString receivedFileName(const QString &given);
