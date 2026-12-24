// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/update/update_error.h"

// What went wrong while looking for a version or installing it, and what the user can do.
QString updateErrorText(const UpdateError &error, const QString &version);
