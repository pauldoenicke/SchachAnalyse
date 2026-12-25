// SPDX-License-Identifier: GPL-3.0-or-later
#include "presentation/shared_board.h"

#include "core/notation/uci.h"

#include <algorithm>

namespace {

std::vector<room::Mark> marksOf(const QList<DrawnShape> &shapes)
{
    std::vector<room::Mark> marks;
    for (const DrawnShape &shape : shapes) {
        const bool fits = shape.from >= 0 && shape.from < 64 && shape.to >= 0 && shape.to < 64 && shape.color >= 0
            && shape.color < room::kMarkColors;
        if (fits && std::ssize(marks) < room::kMostMarks)
            marks.push_back({shape.from, shape.to, shape.color});
    }
    return marks;
}

} // namespace

std::optional<SharedPlace> sharedPlace(const core::Game &game, core::Game::NodeId node)
{
    if (!game.contains(node))
        return std::nullopt;
    const std::vector<core::Game::NodeId> &mainLine = game.mainLine();
    SharedPlace place;
    for (auto id = node; ; id = game.node(id).parent) {
        if (const auto found = std::ranges::find(mainLine, id); found != mainLine.end()) {
            place.ply = static_cast<int>(found - mainLine.begin());
            break;
        }
        if (std::ssize(place.line) == room::kLongestSharedLine)
            return std::nullopt;
        place.line.push_back(core::writeUci(*game.node(id).move));
    }
    std::ranges::reverse(place.line);
    return place;
}

std::optional<core::Game::NodeId> nodeAt(const core::Game &game, int ply, const std::vector<std::string> &line)
{
    if (ply < 0 || ply >= std::ssize(game.mainLine()))
        return std::nullopt;
    core::Game::NodeId id = game.mainLine()[static_cast<std::size_t>(ply)];
    for (const std::string &text : line) {
        const std::optional<core::Move> move = core::readUci(game.node(id).position, text);
        const std::vector<core::Game::NodeId> &children = game.node(id).children;
        const auto child = std::ranges::find_if(children, [&](core::Game::NodeId next) { return game.node(next).move == move; });
        if (!move || child == children.end())
            return std::nullopt;
        id = *child;
    }
    return id;
}

std::optional<room::SharedView> sharedView(const core::Game &game, core::Game::NodeId node, const BoardDrawing &drawing)
{
    std::optional<SharedPlace> place = sharedPlace(game, node);
    if (!place)
        return std::nullopt;
    return room::SharedView{place->ply, std::move(place->line), marksOf(drawing.squares()), marksOf(drawing.arrows())};
}

MovePath pathOf(const core::Game &game, const room::SharedView &view)
{
    if (view.ply < 0 || view.ply >= std::ssize(game.mainLine()))
        return {};
    MovePath path{static_cast<int>(game.mainLine()[static_cast<std::size_t>(view.ply)]), {}, static_cast<int>(view.line.size())};
    for (const std::string &move : view.line)
        path.moves.append(QString::fromStdString(move));
    return path;
}

int newMovesOf(const core::Game &game, const room::SharedView &view)
{
    if (view.ply < 0 || view.ply >= std::ssize(game.mainLine()))
        return 0;
    core::Game::NodeId id = game.mainLine()[static_cast<std::size_t>(view.ply)];
    for (std::size_t index = 0; index < view.line.size(); ++index) {
        const std::optional<core::Move> move = core::readUci(game.node(id).position, view.line[index]);
        const std::vector<core::Game::NodeId> &children = game.node(id).children;
        const auto child = std::ranges::find_if(children, [&](core::Game::NodeId next) { return game.node(next).move == move; });
        if (!move || child == children.end())
            return static_cast<int>(view.line.size() - index);
        id = *child;
    }
    return 0;
}

QList<DrawnShape> shapesOf(const std::vector<room::Mark> &marks)
{
    QList<DrawnShape> shapes;
    for (const room::Mark &mark : marks)
        shapes.append({mark.from, mark.to, mark.color});
    return shapes;
}
