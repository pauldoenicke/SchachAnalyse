// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/piece.h"

#include <QString>

// Name of the image file, for example wK for the white king.
QString pieceCode(const core::Piece &piece);

// Name for people, for example "Weißer König".
QString pieceName(const core::Piece &piece);
