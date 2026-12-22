// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/rules/position.h"

#include <chess.hpp>

#include <utility>

namespace core {

namespace {

constexpr int kSeventyFiveMoves = 150;

class Board : public chess::Board
{
public:
    explicit Board(const std::string &fen) : chess::Board(fen) { }

    // Returns whether the move resets the counter of the 50-move rule.
    bool play(chess::Move move)
    {
        makeMove<true>(move);
        const bool resets = hfm_ == 0;
        // The library's counter overflows at 256, and its history would grow with every copy.
        hfm_ = 0;
        prev_states_.clear();
        return resets;
    }

    bool repeats(const Board &other) const
    {
        return board_ == other.board_ && stm_ == other.stm_ && cr_ == other.cr_ && ep_sq_ == other.ep_sq_;
    }
};

chess::Color toLibrary(Color color)
{
    return color == Color::White ? chess::Color::WHITE : chess::Color::BLACK;
}

Square fromLibrary(chess::Square square)
{
    return Square{static_cast<std::uint8_t>(square.index())};
}

// PieceType has the same order as in the library.
PieceType fromLibrary(chess::PieceType type)
{
    return static_cast<PieceType>(static_cast<int>(type));
}

Move fromLibrary(chess::Move move)
{
    Move result{fromLibrary(move.from()), fromLibrary(move.to())};
    if (move.typeOf() == chess::Move::PROMOTION)
        result.promotion = fromLibrary(move.promotionType());
    // The library uses the square of the rook as the target.
    if (move.typeOf() == chess::Move::CASTLING)
        result.to = Square::at(result.to.file() > result.from.file() ? 6 : 2, result.from.rank());
    return result;
}

chess::Movelist legalMovesOf(const Board &board)
{
    chess::Movelist moves;
    chess::movegen::legalmoves(moves, board);
    return moves;
}

// Like FIDE 5.2.2, but by material only. Does not detect locked pawn chains.
bool isMaterialInsufficient(const Board &board)
{
    using chess::PieceType;
    if (board.pieces(PieceType::PAWN, PieceType::ROOK, PieceType::QUEEN))
        return false;
    const chess::Bitboard knights = board.pieces(PieceType::KNIGHT);
    chess::Bitboard bishops = board.pieces(PieceType::BISHOP);
    if (knights.count() + bishops.count() <= 1)
        return true;
    if (knights)
        return false;
    const chess::Square first(bishops.pop());
    while (bishops) {
        if (!chess::Square::same_color(first, chess::Square(bishops.pop())))
            return false;
    }
    return true;
}

} // namespace

struct Position::State
{
    Board board;
    int halfmoveClock;
    int fullmoveNumber;
};

Position::Position()
{
    static const Position start(std::string(chess::constants::STARTPOS), 0, 1);
    state_ = start.state_;
}

Position::Position(std::shared_ptr<const State> state) : state_(std::move(state)) { }

Position::Position(const std::string &board, int halfmoveClock, int fullmoveNumber)
{
    const State loaded{Board(board), halfmoveClock, fullmoveNumber};
    // The copy drops the memory that the library reserves for its history.
    state_ = std::make_shared<const State>(loaded);
}

Color Position::sideToMove() const
{
    return state_->board.sideToMove() == chess::Color::WHITE ? Color::White : Color::Black;
}

std::optional<Piece> Position::pieceAt(Square square) const
{
    if (square.index >= 64)
        return std::nullopt;
    const chess::Piece piece = state_->board.at(chess::Square(square.index));
    if (piece == chess::Piece::NONE)
        return std::nullopt;
    return Piece{piece.color() == chess::Color::WHITE ? Color::White : Color::Black, fromLibrary(piece.type())};
}

Square Position::kingSquare(Color color) const
{
    return fromLibrary(state_->board.kingSq(toLibrary(color)));
}

int Position::halfmoveClock() const
{
    return state_->halfmoveClock;
}

int Position::fullmoveNumber() const
{
    return state_->fullmoveNumber;
}

bool Position::inCheck() const
{
    return state_->board.inCheck();
}

std::vector<Move> Position::legalMoves() const
{
    const chess::Movelist moves = legalMovesOf(state_->board);
    std::vector<Move> result;
    result.reserve(static_cast<std::size_t>(moves.size()));
    for (const chess::Move move : moves)
        result.push_back(fromLibrary(move));
    return result;
}

std::optional<Position> Position::after(const Move &move) const
{
    for (const chess::Move candidate : legalMovesOf(state_->board)) {
        if (fromLibrary(candidate) != move)
            continue;
        const auto next = std::make_shared<State>(*state_);
        next->halfmoveClock = next->board.play(candidate) ? 0 : state_->halfmoveClock + 1;
        if (sideToMove() == Color::Black)
            ++next->fullmoveNumber;
        return Position(next);
    }
    return std::nullopt;
}

Ending Position::ending() const
{
    if (!chess::movegen::anylegalmoves(state_->board))
        return inCheck() ? Ending::Checkmate : Ending::Stalemate;
    if (isMaterialInsufficient(state_->board))
        return Ending::InsufficientMaterial;
    if (state_->halfmoveClock >= kSeventyFiveMoves)
        return Ending::SeventyFiveMoves;
    return Ending::None;
}

bool Position::repeats(const Position &other) const
{
    return state_->board.repeats(other.state_->board);
}

std::string Position::fen() const
{
    return state_->board.getFen(false) + ' ' + std::to_string(state_->halfmoveClock) + ' '
        + std::to_string(state_->fullmoveNumber);
}

bool Position::canCaptureKing() const
{
    const chess::Color mover = state_->board.sideToMove();
    return state_->board.isAttacked(state_->board.kingSq(~mover), mover);
}

bool Position::hasImpossibleCheck() const
{
    using chess::PieceType;
    const Board &board = state_->board;
    const chess::Bitboard checkers = board.checkers();
    // A single move, including en passant and promotion, never adds two checks of the same kind. The library
    // relies on this and otherwise generates moves that leave the king in check.
    const auto diagonal = chess::attacks::bishop(board.kingSq(board.sideToMove()), board.occ());
    return checkers.count() > 2 || (checkers & board.pieces(PieceType::PAWN)).count() > 1
        || (checkers & board.pieces(PieceType::KNIGHT)).count() > 1
        || (checkers & board.pieces(PieceType::BISHOP, PieceType::QUEEN) & diagonal).count() > 1;
}

} // namespace core
