// SPDX-License-Identifier: GPL-3.0-or-later
#include "load/game_choice_model.h"

#include "game/player.h"

int GameChoiceModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant GameChoiceModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const core::Game &game = games_.at(static_cast<std::size_t>(index.row()));
    if (role == PlayersRole) {
        return tr("%1 gegen %2").arg(playerAt(game, core::Game::kStart, core::Color::White).name,
                                     playerAt(game, core::Game::kStart, core::Color::Black).name);
    }
    if (role == DetailsRole) {
        QStringList details;
        for (const char *name : {"Date", "Event"}) {
            const auto text = QString::fromUtf8(game.header(name).data(), game.header(name).size());
            if (!text.isEmpty() && !text.startsWith(u'?'))
                details << text;
        }
        details << (game.result() == core::Result::Open ? tr("offen") : QString::fromUtf8(core::toText(game.result()).data()));
        // The main line begins with the position before the first move.
        details << tr("Züge: %1").arg(game.mainLine().size() / 2);
        return details.join(QStringLiteral(" · "));
    }
    return {};
}

QHash<int, QByteArray> GameChoiceModel::roleNames() const
{
    return {{PlayersRole, "players"}, {DetailsRole, "details"}};
}

void GameChoiceModel::setGames(std::vector<core::Game> games)
{
    beginResetModel();
    games_ = std::move(games);
    endResetModel();
    emit countChanged();
}
