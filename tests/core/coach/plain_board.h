// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <array>
#include <cctype>
#include <cstdlib>
#include <string>

// A second, deliberately simple look at the board, to check what the coach claims. It reads the FEN and shares no
// code with core/coach/.
class PlainBoard
{
public:
    explicit PlainBoard(const core::Position &position)
    {
        cells_.fill(' ');
        int file = 0;
        int rank = 7;
        for (const char c : position.fen()) {
            if (c == ' ')
                break;
            if (c == '/') {
                --rank;
                file = 0;
            } else if (std::isdigit(static_cast<unsigned char>(c))) {
                file += c - '0';
            } else {
                cells_[rank * 8 + file++] = c;
            }
        }
    }

    char at(core::Square square) const { return cells_[square.index]; }
    bool isWhite(core::Square square) const { return std::isupper(static_cast<unsigned char>(at(square))) != 0; }

    static int worth(char piece)
    {
        switch (std::tolower(static_cast<unsigned char>(piece))) {
        case 'p': return 1;
        case 'n':
        case 'b': return 3;
        case 'r': return 5;
        case 'q': return 9;
        case 'k': return 100;
        default: return 0;
        }
    }

    // White minus Black, without the kings
    int material() const
    {
        int sum = 0;
        for (const char piece : cells_) {
            if (piece != ' ' && std::tolower(static_cast<unsigned char>(piece)) != 'k')
                sum += std::isupper(static_cast<unsigned char>(piece)) ? worth(piece) : -worth(piece);
        }
        return sum;
    }

    bool attacks(int from, int to) const
    {
        const int files = to % 8 - from % 8;
        const int ranks = to / 8 - from / 8;
        const int longer = std::max(std::abs(files), std::abs(ranks));
        const int shorter = std::min(std::abs(files), std::abs(ranks));
        const bool straight = shorter == 0 && longer > 0;
        const bool diagonal = shorter == longer && longer > 0;
        switch (cells_[from]) {
        case 'P': return ranks == 1 && std::abs(files) == 1;
        case 'p': return ranks == -1 && std::abs(files) == 1;
        case 'N':
        case 'n': return longer == 2 && shorter == 1;
        case 'K':
        case 'k': return longer == 1;
        case 'B':
        case 'b': return diagonal && isFree(from, to);
        case 'R':
        case 'r': return straight && isFree(from, to);
        case 'Q':
        case 'q': return (diagonal || straight) && isFree(from, to);
        default: return false;
        }
    }
    bool attacks(core::Square from, core::Square to) const { return attacks(from.index, to.index); }

    // Could this side take here without leaving its own king in check?
    bool canTake(bool white, core::Square target) const { return cheapest(white, target.index) >= 0; }

    // What the piece wins by capturing here if both sides only take on this square
    int exchange(int from, int to) const
    {
        const PlainBoard after = moved(from, to);
        const int reply = after.cheapest(!isupper(static_cast<unsigned char>(cells_[from])), to);
        return worth(cells_[to]) - (reply < 0 ? 0 : std::max(0, after.exchange(reply, to)));
    }

    PlainBoard without(core::Square square) const
    {
        PlainBoard board = *this;
        board.cells_[square.index] = ' ';
        return board;
    }

private:
    bool isFree(int from, int to) const
    {
        const auto sign = [](int value) { return (value > 0) - (value < 0); };
        const int step = sign(to / 8 - from / 8) * 8 + sign(to % 8 - from % 8);
        for (int square = from + step; square != to; square += step) {
            if (cells_[square] != ' ')
                return false;
        }
        return true;
    }

    PlainBoard moved(int from, int to) const
    {
        PlainBoard board = *this;
        board.cells_[to] = board.cells_[from];
        board.cells_[from] = ' ';
        return board;
    }

    bool isInCheck(bool white) const
    {
        const int king = static_cast<int>(std::string_view(cells_.data(), cells_.size()).find(white ? 'K' : 'k'));
        for (int from = 0; from < 64; ++from) {
            if (cells_[from] != ' ' && (std::isupper(static_cast<unsigned char>(cells_[from])) != 0) != white
                && attacks(from, king))
                return true;
        }
        return false;
    }

    int cheapest(bool white, int target) const
    {
        int best = -1;
        for (int from = 0; from < 64; ++from) {
            if (cells_[from] == ' ' || (std::isupper(static_cast<unsigned char>(cells_[from])) != 0) != white
                || !attacks(from, target) || moved(from, target).isInCheck(white))
                continue;
            if (best < 0 || worth(cells_[from]) < worth(cells_[best]))
                best = from;
        }
        return best;
    }

    std::array<char, 64> cells_;
};
