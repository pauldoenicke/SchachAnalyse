// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/engine.h"

#include <QString>

// Explains why there is no analysis and what the user can do, in the display language.
QString engineErrorText(EngineError::Code code);
