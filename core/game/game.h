// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/result.h"
#include "core/rules/position.h"

#include <chrono>
#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace core {

// Game as a tree of moves. The main line holds the played moves, everything else is analysis.
// Variations can nest as deeply as there are moves, so do not walk the tree recursively.
class Game
{
public:
    // Stays valid as long as the game exists.
    using NodeId = std::size_t;
    static constexpr NodeId kStart = 0;

    struct Header
    {
        std::string name;
        std::string value;
    };

    struct Annotation
    {
        std::string commentBefore; // only before the first move of a variation
        std::string comment;
        std::vector<int> nags; // annotation glyphs from 0 to 255 as in the PGN standard, for example 1 for !
        std::optional<std::chrono::milliseconds> clock; // time left after the move
    };

    struct Node
    {
        NodeId parent;
        std::optional<Move> move; // only missing at the start
        Position position; // after the move
        bool played = false; // belongs to the main line
        std::vector<NodeId> children; // first the continuation, then its alternatives
        Annotation annotation;
    };

    explicit Game(const Position &start = Position());

    // Headers in the order they were added. Result and starting position do not belong here.
    const std::vector<Header> &headers() const { return headers_; }
    std::string_view header(std::string_view name) const;
    void setHeader(std::string_view name, std::string_view value);

    Result result() const { return result_; }
    void setResult(Result result) { result_ = result; }

    bool contains(NodeId id) const { return id < nodes_.size(); }
    const Node &node(NodeId id) const { return nodes_.at(id); }
    Annotation &annotation(NodeId id) { return nodes_.at(id).annotation; }

    // Begins with kStart.
    const std::vector<NodeId> &mainLine() const { return mainLine_; }

    // The following functions return nothing if the move is not legal.
    // Extends the main line by a played move. Also returns nothing once the game has ended on the board.
    std::optional<NodeId> play(const Move &move);
    // Like play, but for reading files: some games went on after a fivefold repetition or 75 moves.
    std::optional<NodeId> record(const Move &move);
    // Analysis move, added as the last alternative. A move that already exists is reused.
    std::optional<NodeId> explore(NodeId parent, const Move &move);
    // Like explore, but makes the move the continuation and existing children its alternatives.
    // A played move always stays the continuation.
    std::optional<NodeId> extend(NodeId parent, const Move &move);

    Ending endingAt(NodeId id) const;
    DrawClaims drawClaimsAt(NodeId id) const;

    // Decides whether coach and presentation are allowed. Only the result and the played moves count,
    // not a mate in a variation and not an unclaimed draw. A custom starting position without played moves
    // is a mere position and never finished.
    // A game that was broken off is finished as well, although it has no result, see markAbandoned().
    bool isFinished() const;
    // Nobody will go on with this game, for example because a player has disappeared. Sets the header "Termination"
    // of the PGN standard, so a file remembers it.
    void markAbandoned() { setHeader("Termination", "abandoned"); }

private:
    std::optional<NodeId> childWith(NodeId parent, const Move &move) const;
    std::optional<NodeId> insert(NodeId parent, const Move &move, bool first);
    int occurrences(NodeId id) const;

    std::vector<Header> headers_;
    Result result_ = Result::Open;
    std::deque<Node> nodes_; // Unlike vector, this keeps references valid when adding moves.
    std::vector<NodeId> mainLine_;
};

} // namespace core
