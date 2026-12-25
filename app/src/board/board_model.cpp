// SPDX-License-Identifier: GPL-3.0-or-later
#include "board/board_model.h"

#include "board/piece_name.h"

#include <algorithm>

int BoardModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 64;
}

QVariant BoardModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const int square = index.row();
    switch (role) {
    case PieceRole: {
        const auto piece = position_.pieceAt({static_cast<std::uint8_t>(square)});
        return piece ? pieceCode(*piece) : QString();
    }
    case LastMoveRole: return lastMove_ && (lastMove_->from.index == square || lastMove_->to.index == square);
    case SelectedRole: return square == selected_;
    case TargetRole: return isTarget(square);
    case CheckRole: return square == checkedKing_;
    case NameRole: return squareName(square);
    default: return {};
    }
}

QHash<int, QByteArray> BoardModel::roleNames() const
{
    return {{PieceRole, "piece"}, {LastMoveRole, "lastMove"}, {SelectedRole, "selected"},
            {TargetRole, "target"}, {CheckRole, "check"}, {NameRole, "name"}};
}

void BoardModel::show(const core::Position &position, const std::optional<core::Move> &lastMove)
{
    position_ = position;
    lastMove_ = lastMove;
    checkedKing_ = position.inCheck() ? position.kingSquare(position.sideToMove()).index : -1;
    selected_ = -1;
    moves_.clear();
    update();
    emit positionReplaced();
}

void BoardModel::select(int square)
{
    const core::Square origin{static_cast<std::uint8_t>(square)};
    const auto piece = position_.pieceAt(origin);
    const int selected = movable_ && piece && piece->color == position_.sideToMove() ? square : -1;
    if (selected == selected_)
        return;
    selected_ = selected;
    moves_.clear();
    if (selected >= 0) {
        moves_ = position_.legalMoves();
        std::erase_if(moves_, [origin](const core::Move &move) { return move.from != origin; });
    }
    update();
}

bool BoardModel::isTarget(int square) const
{
    return std::ranges::any_of(moves_, [square](const core::Move &move) { return move.to.index == square; });
}

void BoardModel::update()
{
    emit dataChanged(index(0), index(63));
    emit selectionChanged();
}

QString BoardModel::squareName(int square) const
{
    const core::Square place{static_cast<std::uint8_t>(square)};
    QStringList parts{QChar(u'a' + place.file()) + QString::number(place.rank() + 1)};
    if (const auto piece = position_.pieceAt(place))
        parts << pieceName(*piece);
    if (square == selected_)
        parts << tr("ausgewählt");
    if (isTarget(square))
        parts << tr("möglicher Zug");
    if (square == checkedKing_)
        parts << tr("im Schach");
    if (data(index(square), LastMoveRole).toBool())
        parts << tr("letzter Zug");
    return parts.join(QStringLiteral(", "));
}
