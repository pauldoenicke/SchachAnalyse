// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/coach/castling_rights.h"

namespace core {

bool mayCastle(const Position &position, Color color)
{
    const std::string fen = position.fen();
    const std::size_t rights = fen.find(' ') + 3; // behind the side to move
    return fen.substr(rights, fen.find(' ', rights) - rights).find_first_of(color == Color::White ? "KQ" : "kq")
        != std::string::npos;
}

} // namespace core
