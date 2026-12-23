// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/coach/explanation.h"

#include <QString>

// The whole explanation in at most three sentences. The same move always gets the same text.
QString explanationText(const core::MoveExplanation &explanation);
