// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/move_list_model.h"

#include "game/move_text.h"

#include <vector>

namespace {

QString resultText(core::Result result)
{
    switch (result) {
    case core::Result::WhiteWins: return MoveListModel::tr("1-0, Weiß gewinnt");
    case core::Result::BlackWins: return MoveListModel::tr("0-1, Schwarz gewinnt");
    case core::Result::Draw: return MoveListModel::tr("½-½, Remis");
    case core::Result::Open: break;
    }
    return {};
}

} // namespace

int MoveListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(content_.size());
}

QVariant MoveListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const Row &row = content_.at(index.row());
    switch (role) {
    case KindRole: return row.kind;
    case NumberRole: return row.number;
    case WhiteNodeRole: return row.white.node;
    case WhiteTextRole: return row.white.text;
    case BlackNodeRole: return row.black.node;
    case BlackTextRole: return row.black.text;
    case PartsRole: return QVariant::fromValue(row.parts);
    case DepthRole: return row.depth;
    case TextRole: return row.text;
    default: return {};
    }
}

QHash<int, QByteArray> MoveListModel::roleNames() const
{
    return {{KindRole, "kind"}, {NumberRole, "number"}, {WhiteNodeRole, "whiteNode"}, {WhiteTextRole, "whiteText"},
            {BlackNodeRole, "blackNode"}, {BlackTextRole, "blackText"}, {PartsRole, "parts"}, {DepthRole, "depth"},
            {TextRole, "text"}};
}

void MoveListModel::show(const core::Game &game)
{
    struct Step
    {
        core::Game::NodeId id;
        int depth;
        bool beginsVariation = false;
        bool result = false; // the end of the played moves instead of a move
    };

    beginResetModel();
    content_.clear();
    rows_.clear();

    if (const QString comment = commentText(game.node(core::Game::kStart).annotation.comment); !comment.isEmpty())
        content_.append({.kind = Comment, .text = comment});

    // Variations nest as deeply as strangers like, hence a list of open steps instead of recursion.
    std::vector<Step> open;
    const auto addContinuation = [&](core::Game::NodeId parent, int depth) {
        const auto &children = game.node(parent).children;
        if (!children.empty())
            open.push_back({children.front(), depth});
        // Separates the played moves from those that were only tried out afterwards.
        if (parent == game.mainLine().back())
            open.push_back({.id = parent, .depth = 0, .result = true});
    };
    addContinuation(core::Game::kStart, 0);

    while (!open.empty()) {
        const Step step = open.back();
        open.pop_back();
        if (step.result) {
            if (const QString text = resultText(game.result()); !text.isEmpty())
                content_.append({.kind = Result, .text = text});
            continue;
        }
        if (step.depth == 0)
            addToMainLine(game, step.id);
        else
            addToVariation(game, step.id, step.depth, step.beginsVariation);

        // Taken from the end, so the continuation comes after the alternatives to this move.
        addContinuation(step.id, step.depth);
        if (!step.beginsVariation) {
            const auto &siblings = game.node(game.node(step.id).parent).children;
            for (std::size_t i = siblings.size() - 1; i > 0; --i)
                open.push_back({siblings[i], step.depth + 1, true});
        }
    }
    endResetModel();
}

void MoveListModel::addToMainLine(const core::Game &game, core::Game::NodeId id)
{
    const core::Position &before = game.node(game.node(id).parent).position;
    const bool white = before.sideToMove() == core::Color::White;
    // A comment or a variation in between separates the two moves.
    if (white || content_.isEmpty() || content_.last().kind != Moves || content_.last().black.node >= 0)
        content_.append({.kind = Moves, .number = before.fullmoveNumber()});
    VariationPart &move = white ? content_.last().white : content_.last().black;
    move = {static_cast<int>(id), moveText(game, id)};
    rows_.insert(static_cast<int>(id), static_cast<int>(content_.size()) - 1);

    if (const QString comment = commentText(game.node(id).annotation.comment); !comment.isEmpty())
        content_.append({.kind = Comment, .text = comment});
}

void MoveListModel::addToVariation(const core::Game &game, core::Game::NodeId id, int depth, bool begins)
{
    const core::Game::Annotation &annotation = game.node(id).annotation;
    if (begins || content_.last().kind != Variation || content_.last().depth != depth)
        content_.append({.kind = Variation, .depth = depth});
    Row &row = content_.last();

    if (const QString comment = commentText(annotation.commentBefore); !comment.isEmpty())
        row.parts.append({-1, comment});

    const core::Position &before = game.node(game.node(id).parent).position;
    const QString number = QString::number(before.fullmoveNumber());
    QString text = moveText(game, id);
    if (before.sideToMove() == core::Color::White)
        text.prepend(number + QStringLiteral(". "));
    else if (row.parts.isEmpty() || row.parts.last().node < 0)
        text.prepend(number + QStringLiteral("… "));
    row.parts.append({static_cast<int>(id), text});
    rows_.insert(static_cast<int>(id), static_cast<int>(content_.size()) - 1);

    if (const QString comment = commentText(annotation.comment); !comment.isEmpty())
        row.parts.append({-1, comment});
}
