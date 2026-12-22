// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/notation/san.h"

#include <cstdlib>

namespace core {

namespace {

// Same order as PieceType
constexpr std::string_view kPieceLetters = "PNBRQK";

bool isFile(char c)
{
    return c >= 'a' && c <= 'h';
}

bool isRank(char c)
{
    return c >= '1' && c <= '8';
}

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

std::optional<PieceType> pieceFromLetter(char c)
{
    const std::size_t index = kPieceLetters.find(c);
    if (index == std::string_view::npos)
        return std::nullopt;
    return static_cast<PieceType>(index);
}

std::string_view withoutSuffixes(std::string_view text)
{
    while (!text.empty()) {
        const std::size_t dollar = text.find_last_not_of("0123456789");
        if (std::string_view("+#!?").find(text.back()) != std::string_view::npos)
            text.remove_suffix(1);
        else if (text.ends_with("e.p."))
            text.remove_suffix(4);
        else if (text.ends_with("ep"))
            text.remove_suffix(2);
        else if (isDigit(text.back()) && dollar != std::string_view::npos && text[dollar] == '$')
            text = text.substr(0, dollar);
        else
            break;
    }
    return text;
}

// Target file of the king: 6 for g, 2 for c, 0 if this is not castling
int castlingFile(std::string_view text)
{
    std::string letters(text);
    for (char &c : letters) {
        if (c == '0' || c == 'o')
            c = 'O';
    }
    return letters == "O-O" ? 6 : letters == "O-O-O" ? 2 : 0;
}

struct Pattern
{
    PieceType piece = PieceType::Pawn;
    std::optional<int> fromFile;
    std::optional<int> fromRank;
    Square to;
    std::optional<PieceType> promotion;
};

std::optional<Pattern> readPattern(std::string_view text)
{
    Pattern pattern;
    if (!text.empty()) {
        if (const std::optional<PieceType> piece = pieceFromLetter(text.front())) {
            pattern.piece = *piece;
            text.remove_prefix(1);
        }
    }

    if (text.size() > 2 && !isRank(text.back())) {
        const char letter = text.back() >= 'a' ? static_cast<char>(text.back() - 'a' + 'A') : text.back();
        pattern.promotion = pieceFromLetter(letter);
        if (!pattern.promotion)
            return std::nullopt;
        text.remove_suffix(1);
        if (text.back() == '=')
            text.remove_suffix(1);
    }

    if (text.size() < 2 || !isRank(text.back()) || !isFile(text[text.size() - 2]))
        return std::nullopt;
    pattern.to = Square::at(text[text.size() - 2] - 'a', text.back() - '1');
    text.remove_suffix(2);

    if (!text.empty() && std::string_view("x:-").find(text.back()) != std::string_view::npos)
        text.remove_suffix(1);
    if (!text.empty() && isFile(text.front())) {
        pattern.fromFile = text.front() - 'a';
        text.remove_prefix(1);
    }
    if (!text.empty() && isRank(text.front())) {
        pattern.fromRank = text.front() - '1';
        text.remove_prefix(1);
    }
    if (!text.empty())
        return std::nullopt;
    return pattern;
}

bool isCastling(const Position &position, const Move &move)
{
    return position.pieceAt(move.from)->type == PieceType::King && std::abs(move.to.file() - move.from.file()) == 2;
}

bool matches(const Position &position, const Pattern &pattern, const Move &move)
{
    return position.pieceAt(move.from)->type == pattern.piece && move.to == pattern.to
        && (!pattern.fromFile || *pattern.fromFile == move.from.file())
        && (!pattern.fromRank || *pattern.fromRank == move.from.rank())
        // Without a piece all four promotions match, which makes the move ambiguous.
        && (!pattern.promotion || pattern.promotion == move.promotion) && !isCastling(position, move);
}

std::string origin(const Position &position, const Move &move, PieceType piece)
{
    bool needed = false;
    bool sameFile = false;
    bool sameRank = false;
    for (const Move &other : position.legalMoves()) {
        if (other.from == move.from || other.to != move.to || position.pieceAt(other.from)->type != piece)
            continue;
        needed = true;
        sameFile |= other.from.file() == move.from.file();
        sameRank |= other.from.rank() == move.from.rank();
    }
    std::string text;
    if (needed && (!sameFile || sameRank))
        text += static_cast<char>('a' + move.from.file());
    if (needed && sameFile)
        text += static_cast<char>('1' + move.from.rank());
    return text;
}

} // namespace

SanResult readSan(const Position &position, std::string_view text)
{
    text = withoutSuffixes(text);

    if (const int file = castlingFile(text)) {
        for (const Move &move : position.legalMoves()) {
            if (isCastling(position, move) && move.to.file() == file)
                return {move, SanError::None};
        }
        return {std::nullopt, SanError::Illegal};
    }

    const std::optional<Pattern> pattern = readPattern(text);
    if (!pattern)
        return {std::nullopt, SanError::Malformed};

    std::optional<Move> found;
    for (const Move &move : position.legalMoves()) {
        if (!matches(position, *pattern, move))
            continue;
        if (found)
            return {std::nullopt, SanError::Ambiguous};
        found = move;
    }
    return {found, found ? SanError::None : SanError::Illegal};
}

std::string writeSan(const Position &position, const Move &move)
{
    const std::optional<Position> next = position.after(move);
    if (!next)
        return {};

    std::string text;
    const PieceType piece = position.pieceAt(move.from)->type;
    if (isCastling(position, move)) {
        text = move.to.file() == 6 ? "O-O" : "O-O-O";
    } else {
        // Pawns only move diagonally when capturing, including en passant.
        const bool captures = position.pieceAt(move.to) || (piece == PieceType::Pawn && move.from.file() != move.to.file());
        if (piece != PieceType::Pawn) {
            text += kPieceLetters[static_cast<std::size_t>(piece)];
            text += origin(position, move, piece);
        } else if (captures) {
            text += static_cast<char>('a' + move.from.file());
        }
        if (captures)
            text += 'x';
        text += static_cast<char>('a' + move.to.file());
        text += static_cast<char>('1' + move.to.rank());
        if (move.promotion) {
            text += '=';
            text += kPieceLetters[static_cast<std::size_t>(*move.promotion)];
        }
    }
    if (next->inCheck())
        text += next->ending() == Ending::Checkmate ? '#' : '+';
    return text;
}

} // namespace core
