// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/notation/fen.h"

#include <QtGlobal>

inline core::Position positionFromFen(std::string_view fen)
{
    const core::FenResult result = core::readFen(fen);
    if (!result.position)
        qFatal("Invalid FEN in test: %s", std::string(fen).c_str());
    return *result.position;
}
