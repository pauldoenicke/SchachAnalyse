// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/game/game.h"

#include <algorithm>

namespace core {

namespace {

constexpr int kFiftyMoves = 100;

// Programs differ in upper and lower case.
bool isAbandoned(std::string_view termination)
{
    return std::ranges::equal(termination, std::string_view("abandoned"), {},
                              [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
}

} // namespace

Game::Game(const Position &start) : nodes_{Node{kStart, std::nullopt, start, false, {}, {}}}, mainLine_{kStart} { }

std::string_view Game::header(std::string_view name) const
{
    for (const Header &header : headers_) {
        if (header.name == name)
            return header.value;
    }
    return {};
}

void Game::setHeader(std::string_view name, std::string_view value)
{
    for (Header &header : headers_) {
        if (header.name == name) {
            header.value = value;
            return;
        }
    }
    headers_.push_back({std::string(name), std::string(value)});
}

std::optional<Game::NodeId> Game::play(const Move &move)
{
    if (endingAt(mainLine_.back()) != Ending::None)
        return std::nullopt;
    return record(move);
}

std::optional<Game::NodeId> Game::record(const Move &move)
{
    const std::optional<NodeId> id = extend(mainLine_.back(), move);
    if (id) {
        nodes_[*id].played = true;
        mainLine_.push_back(*id);
    }
    return id;
}

std::optional<Game::NodeId> Game::explore(NodeId parent, const Move &move)
{
    if (const std::optional<NodeId> child = childWith(parent, move))
        return child;
    return insert(parent, move, false);
}

std::optional<Game::NodeId> Game::extend(NodeId parent, const Move &move)
{
    const std::vector<NodeId> &children = node(parent).children;
    if (!children.empty() && node(children.front()).played)
        return explore(parent, move);
    if (const std::optional<NodeId> child = childWith(parent, move)) {
        std::vector<NodeId> &siblings = nodes_[parent].children;
        const auto position = std::find(siblings.begin(), siblings.end(), *child);
        std::rotate(siblings.begin(), position, position + 1);
        return child;
    }
    return insert(parent, move, true);
}

std::optional<Game::NodeId> Game::childWith(NodeId parent, const Move &move) const
{
    for (const NodeId child : node(parent).children) {
        if (node(child).move == move)
            return child;
    }
    return std::nullopt;
}

std::optional<Game::NodeId> Game::insert(NodeId parent, const Move &move, bool first)
{
    const std::optional<Position> position = node(parent).position.after(move);
    if (!position)
        return std::nullopt;
    const NodeId id = nodes_.size();
    nodes_.push_back(Node{parent, move, *position, false, {}, {}});
    std::vector<NodeId> &siblings = nodes_[parent].children;
    siblings.insert(first ? siblings.begin() : siblings.end(), id);
    return id;
}

Ending Game::endingAt(NodeId id) const
{
    const Ending ending = node(id).position.ending();
    if (ending == Ending::None && occurrences(id) >= 5)
        return Ending::FivefoldRepetition;
    return ending;
}

DrawClaims Game::drawClaimsAt(NodeId id) const
{
    if (endingAt(id) != Ending::None)
        return {};
    return {node(id).position.halfmoveClock() >= kFiftyMoves, occurrences(id) >= 3};
}

bool Game::isFinished() const
{
    const bool hasPlayedMoves = mainLine_.size() > 1;
    if (!hasPlayedMoves && node(kStart).position.fen() != Position().fen())
        return false;
    return result_ != Result::Open
        || (hasPlayedMoves && (endingAt(mainLine_.back()) != Ending::None || isAbandoned(header("Termination"))));
}

int Game::occurrences(NodeId id) const
{
    const Position &position = node(id).position;
    int count = 1;
    // The position cannot have occurred before the last pawn move or capture.
    for (int back = position.halfmoveClock(); back > 0 && id != kStart; --back) {
        id = node(id).parent;
        if (node(id).position.repeats(position))
            ++count;
    }
    return count;
}

} // namespace core
