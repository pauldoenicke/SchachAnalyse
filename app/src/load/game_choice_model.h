// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/game/game.h"

#include <QAbstractListModel>
#include <QQmlEngine>

#include <vector>

// Several loaded games, from which the user picks one.
class GameChoiceModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("GameLoader provides the games.")
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role { PlayersRole = Qt::UserRole + 1, DetailsRole };

    using QAbstractListModel::QAbstractListModel;

    int count() const { return static_cast<int>(games_.size()); }
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setGames(std::vector<core::Game> games);
    const core::Game &game(int row) const { return games_.at(static_cast<std::size_t>(row)); }

signals:
    void countChanged();

private:
    std::vector<core::Game> games_;
};
