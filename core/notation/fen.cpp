// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/fen.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <vector>

namespace core {

namespace {

constexpr std::string_view kBlank = " \t\r\n";
constexpr char kEmpty = ' ';

// Pieces as FEN letters, a1 first
using Placement = std::array<char, 64>;

char &on(Placement &placement, int file, int rank)
{
    return placement[Square::at(file, rank).index];
}

std::vector<std::string_view> splitFields(std::string_view text, std::size_t limit)
{
    std::vector<std::string_view> fields;
    while (fields.size() < limit) {
        const std::size_t start = text.find_first_not_of(kBlank);
        if (start == std::string_view::npos)
            break;
        text.remove_prefix(start);
        const std::size_t length = std::min(text.find_first_of(kBlank), text.size());
        fields.push_back(text.substr(0, length));
        text.remove_prefix(length);
    }
    return fields;
}

bool readPlacement(std::string_view text, Placement &placement)
{
    placement.fill(kEmpty);
    int rank = 7;
    int file = 0;
    for (const char c : text) {
        if (c == '/') {
            if (file != 8 || rank == 0)
                return false;
            --rank;
            file = 0;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
        } else if (std::string_view("PNBRQKpnbrqk").find(c) != std::string_view::npos && file < 8) {
            on(placement, file++, rank) = c;
        } else {
            return false;
        }
        if (file > 8)
            return false;
    }
    return rank == 0 && file == 8;
}

FenError checkPieces(const Placement &placement)
{
    const auto count = [&](char piece) { return std::count(placement.begin(), placement.end(), piece); };
    if (count('K') == 0 || count('k') == 0)
        return FenError::MissingKing;
    if (count('K') > 1 || count('k') > 1)
        return FenError::TooManyKings;

    for (int file = 0; file < 8; ++file) {
        for (const int rank : {0, 7}) {
            const char piece = placement[Square::at(file, rank).index];
            if (piece == 'P' || piece == 'p')
                return FenError::PawnOnLastRank;
        }
    }

    // This also bounds the number of legal moves, the library only has room for 256.
    const auto extra = [&](char piece, int atStart) { return std::max(0, static_cast<int>(count(piece)) - atStart); };
    const int promotedWhite = extra('N', 2) + extra('B', 2) + extra('R', 2) + extra('Q', 1);
    const int promotedBlack = extra('n', 2) + extra('b', 2) + extra('r', 2) + extra('q', 1);
    if (count('P') + promotedWhite > 8 || count('p') + promotedBlack > 8)
        return FenError::TooManyPieces;
    return FenError::None;
}

FenError checkCastling(std::string_view text, const Placement &placement)
{
    if (text == "-")
        return FenError::None;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if ((c >= 'A' && c <= 'H') || (c >= 'a' && c <= 'h'))
            return FenError::Chess960Castling;
        if (std::string_view("KQkq").find(c) == std::string_view::npos || text.find(c, i + 1) != std::string_view::npos)
            return FenError::InvalidCastling;
        const bool white = c == 'K' || c == 'Q';
        const int rank = white ? 0 : 7;
        const int rookFile = c == 'K' || c == 'k' ? 7 : 0;
        if (placement[Square::at(4, rank).index] != (white ? 'K' : 'k')
            || placement[Square::at(rookFile, rank).index] != (white ? 'R' : 'r'))
            return FenError::ImpossibleCastling;
    }
    return FenError::None;
}

// Moves the pawn in before back to the square it must have come from.
FenError checkEnPassant(std::string_view text, bool whiteToMove, Placement &before)
{
    if (text.size() != 2 || text[0] < 'a' || text[0] > 'h' || text[1] < '1' || text[1] > '8')
        return FenError::InvalidEnPassant;
    if (text[1] != (whiteToMove ? '6' : '3'))
        return FenError::ImpossibleEnPassant;
    const int file = text[0] - 'a';
    const int step = whiteToMove ? 1 : -1;
    const int target = text[1] - '1';
    char &pawn = on(before, file, target - step);
    char &origin = on(before, file, target + step);
    if (pawn != (whiteToMove ? 'p' : 'P') || origin != kEmpty || on(before, file, target) != kEmpty)
        return FenError::ImpossibleEnPassant;
    std::swap(pawn, origin);
    return FenError::None;
}

std::string toText(const Placement &placement)
{
    std::string text;
    for (int rank = 7; rank >= 0; --rank) {
        int gap = 0;
        for (int file = 0; file < 8; ++file) {
            const char piece = placement[Square::at(file, rank).index];
            if (piece == kEmpty) {
                ++gap;
                continue;
            }
            if (gap > 0)
                text += std::to_string(gap);
            gap = 0;
            text += piece;
        }
        if (gap > 0)
            text += std::to_string(gap);
        if (rank > 0)
            text += '/';
    }
    return text;
}

// Four digits are enough for any game and keep all calculations small.
std::optional<int> readCounter(std::string_view text)
{
    int value = 0;
    const char *end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc() || stop != end || value < 0 || value > 9999)
        return std::nullopt;
    return value;
}

} // namespace

FenResult readFen(std::string_view text)
{
    const auto fail = [](FenError error) { return FenResult{std::nullopt, error}; };

    const std::vector<std::string_view> fields = splitFields(text, 7);
    if (fields.size() < 4 || fields.size() > 6)
        return fail(FenError::WrongFieldCount);

    Placement placement;
    if (!readPlacement(fields[0], placement))
        return fail(FenError::InvalidPlacement);
    if (const FenError error = checkPieces(placement); error != FenError::None)
        return fail(error);
    if (fields[1] != "w" && fields[1] != "b")
        return fail(FenError::InvalidSideToMove);
    const bool whiteToMove = fields[1] == "w";
    if (const FenError error = checkCastling(fields[2], placement); error != FenError::None)
        return fail(error);
    if (fields[3] != "-") {
        Placement before = placement;
        if (const FenError error = checkEnPassant(fields[3], whiteToMove, before); error != FenError::None)
            return fail(error);
        // Before the double step the opponent was to move, so there cannot have been a check yet. Without
        // this test, capturing en passant could expose the own king.
        const Position previous(toText(before) + (whiteToMove ? " b - -" : " w - -"), 0, 1);
        if (previous.canCaptureKing())
            return fail(FenError::ImpossibleEnPassant);
    }

    const std::optional<int> halfmoveClock = fields.size() > 4 ? readCounter(fields[4]) : 0;
    const std::optional<int> fullmoveNumber = fields.size() > 5 ? readCounter(fields[5]) : 1;
    if (!halfmoveClock || !fullmoveNumber)
        return fail(FenError::InvalidCounter);

    std::string board = toText(placement);
    for (const std::string_view field : {fields[1], fields[2], fields[3]})
        board.append(" ").append(field);
    // Some programs start at move 0.
    const Position position(board, *halfmoveClock, std::max(1, *fullmoveNumber));
    if (position.canCaptureKing())
        return fail(FenError::OpponentInCheck);
    if (position.hasImpossibleCheck())
        return fail(FenError::ImpossibleCheck);
    return {position, FenError::None};
}

} // namespace core
