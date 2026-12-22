// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QString>

// Empty if both games are equal, otherwise the first difference. The order of the headers does not matter.
inline QString differenceBetween(const core::Game &a, const core::Game &b)
{
    using core::Game;
    if (a.result() != b.result())
        return QStringLiteral("result");
    if (a.headers().size() != b.headers().size())
        return QStringLiteral("number of headers");
    for (const Game::Header &header : a.headers()) {
        if (b.header(header.name) != header.value)
            return QStringLiteral("header: ") + QString::fromStdString(header.name);
    }
    if (a.mainLine().size() != b.mainLine().size())
        return QStringLiteral("length of the main line");

    std::vector<std::pair<Game::NodeId, Game::NodeId>> open{{Game::kStart, Game::kStart}};
    while (!open.empty()) {
        const auto [idA, idB] = open.back();
        open.pop_back();
        const Game::Node &nodeA = a.node(idA);
        const Game::Node &nodeB = b.node(idB);
        const QString place = QStringLiteral(" at ") + QString::fromStdString(nodeA.position.fen());
        if (nodeA.move != nodeB.move || nodeA.position.fen() != nodeB.position.fen())
            return QStringLiteral("move") + place;
        if (nodeA.annotation.commentBefore != nodeB.annotation.commentBefore
            || nodeA.annotation.comment != nodeB.annotation.comment)
            return QStringLiteral("comment") + place;
        if (nodeA.annotation.nags != nodeB.annotation.nags)
            return QStringLiteral("NAG") + place;
        if (nodeA.annotation.clock != nodeB.annotation.clock)
            return QStringLiteral("clock") + place;
        if (nodeA.children.size() != nodeB.children.size())
            return QStringLiteral("number of variations") + place;
        for (std::size_t i = 0; i < nodeA.children.size(); ++i)
            open.push_back({nodeA.children[i], nodeB.children[i]});
    }
    return {};
}
