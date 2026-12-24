// SPDX-License-Identifier: GPL-3.0-or-later
#include "coach/move_links.h"

#include "coach/move_name.h"
#include "core/notation/uci.h"

namespace {

// Unicode reserves these for internal use, no text contains them.
constexpr QChar kKeyBegins(0xFDD0);
constexpr QChar kNameBegins(0xFDD1);
constexpr QChar kNameEnds(0xFDD2);

QString keyOf(const core::MoveInPosition &move)
{
    return QString::fromStdString(move.position.fen() + ' ' + core::writeUci(move.move));
}

} // namespace

QString markedMove(const core::MoveInPosition &move)
{
    return kKeyBegins + keyOf(move) + kNameBegins + moveName(move) + kNameEnds;
}

void MoveLinks::addLine(int node, const QStringList &moves)
{
    MovePath path{node, moves, 0};
    core::Position position = game_.node(static_cast<core::Game::NodeId>(node)).position;
    for (const core::Move &move : path.movesIn(game_)) {
        ++path.count;
        // If two lines share a move, the first one counts.
        if (const QString key = keyOf({position, move}); !paths_.contains(key))
            paths_.insert(key, path);
        position = *position.after(move);
    }
}

void MoveLinks::addNode(int node)
{
    const core::Game::Node &target = game_.node(static_cast<core::Game::NodeId>(node));
    paths_.insert(keyOf({game_.node(target.parent).position, *target.move}), {.node = node});
}

QList<CoachWord> MoveLinks::wordsOf(const QString &markedText) const
{
    QList<CoachWord> words;
    CoachWord word;
    for (qsizetype i = 0; i < markedText.size(); ++i) {
        const QChar letter = markedText.at(i);
        if (letter == kKeyBegins) {
            const qsizetype name = markedText.indexOf(kNameBegins, i);
            const qsizetype end = markedText.indexOf(kNameEnds, name);
            const MovePath path = paths_.value(markedText.sliced(i + 1, name - i - 1));
            const QString text = markedText.sliced(name + 1, end - name - 1);
            if (path.node >= 0 && word.move.isEmpty()) {
                word.move = text;
                word.path = path;
            } else {
                (word.move.isEmpty() ? word.before : word.after) += text;
            }
            i = end;
        } else if (letter == u' ') {
            words.append(word);
            word = {};
        } else {
            (word.move.isEmpty() ? word.before : word.after) += letter;
        }
    }
    if (word != CoachWord{})
        words.append(word);
    return words;
}
