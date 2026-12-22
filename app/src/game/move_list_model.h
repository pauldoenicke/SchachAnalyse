// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QAbstractListModel>
#include <QHash>
#include <QQmlEngine>

// Part of a variation: a move, or a comment if node is -1.
class VariationPart
{
    Q_GADGET
    QML_VALUE_TYPE(variationPart)
    Q_PROPERTY(int node MEMBER node FINAL)
    Q_PROPERTY(QString text MEMBER text FINAL)

public:
    int node = -1;
    QString text;
};

// Moves of a game as rows: two moves side by side, below them their comments and variations.
class MoveListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("GameSession provides the moves.")

public:
    enum Kind { Moves, Variation, Comment, Result };
    Q_ENUM(Kind)

    enum Role { KindRole = Qt::UserRole + 1, NumberRole, WhiteNodeRole, WhiteTextRole, BlackNodeRole, BlackTextRole,
                PartsRole, DepthRole, TextRole };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void show(const core::Game &game);
    // Row with this move, -1 at the start.
    Q_INVOKABLE int rowOf(int node) const { return rows_.value(node, -1); }

private:
    struct Row
    {
        Kind kind;
        int depth = 0; // nesting of a variation
        int number = 0;
        VariationPart white = {};
        VariationPart black = {};
        QList<VariationPart> parts = {};
        QString text = {};
    };

    void addToMainLine(const core::Game &game, core::Game::NodeId id);
    void addToVariation(const core::Game &game, core::Game::NodeId id, int depth, bool begins);

    QList<Row> content_;
    QHash<int, int> rows_;
};
