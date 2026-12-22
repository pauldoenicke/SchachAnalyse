// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace core {

// Does the game end on the board by itself? Numbers refer to the FIDE Laws of Chess.
enum class Ending {
    None,
    Checkmate, // 5.1.1
    Stalemate, // 5.2.1
    InsufficientMaterial, // 5.2.2
    SeventyFiveMoves, // 9.6.2
    FivefoldRepetition, // 9.6.1
};

// Draws that only take effect once a player claims them.
struct DrawClaims
{
    bool fiftyMoves = false; // 9.3
    bool threefoldRepetition = false; // 9.2

    bool operator==(const DrawClaims &) const = default;
};

} // namespace core
