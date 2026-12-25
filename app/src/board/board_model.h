// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/rules/position.h"

#include <QAbstractListModel>
#include <QQmlEngine>

#include <optional>
#include <vector>

// The 64 squares of the shown position, a1 = 0 to h8 = 63 as in core::Square, with everything that is highlighted.
class BoardModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("GameSession provides the board.")
    Q_PROPERTY(int selected READ selected NOTIFY selectionChanged FINAL)
    // Square the last move led to, or -1
    Q_PROPERTY(int lastMoveTarget READ lastMoveTarget NOTIFY positionReplaced FINAL)

public:
    enum Role { PieceRole = Qt::UserRole + 1, LastMoveRole, SelectedRole, TargetRole, CheckRole, NameRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    // Whether the user may move the pieces of the side to move. Counts from the next show() on.
    void setMovable(bool movable) { movable_ = movable; }
    // Also ends the selection.
    void show(const core::Position &position, const std::optional<core::Move> &lastMove);
    const core::Position &position() const { return position_; }

    int lastMoveTarget() const { return lastMove_ ? lastMove_->to.index : -1; }
    // Selected square or -1
    int selected() const { return selected_; }
    // Selects a piece of the side to move, any other square ends the selection.
    Q_INVOKABLE void select(int square);
    // Can the selected piece move there?
    Q_INVOKABLE bool isTarget(int square) const;

signals:
    void selectionChanged();
    // Another position is shown. Everything that still moves belongs to the old one.
    void positionReplaced();
    // Shows a piece on its new square that was on another one before. Emitted after the squares have changed.
    void relocated(int from, int to);

private:
    void update();
    QString squareName(int square) const;

    core::Position position_;
    std::optional<core::Move> lastMove_;
    bool movable_ = true;
    int checkedKing_ = -1;
    int selected_ = -1;
    std::vector<core::Move> moves_; // of the selected piece
};
