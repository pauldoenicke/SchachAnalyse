// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QIdentityProxyModel>
#include <QQmlEngine>

class GameSearch;

// The games found by a GameSearch with texts for the list. Texts are made when a row is shown, so a
// long history costs nothing.
class SearchResults : public QIdentityProxyModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("PlayerSearch provides the results.")

public:
    enum Role {
        OpponentRole = Qt::UserRole + 1000, // behind the roles of GameSearch
        OpponentRatingRole, // empty if unknown
        OutcomeRole, // win, draw, loss or aborted, also the name of the icon
        ResultRole, // outcome and reason
        PlaysBlackRole,
        DetailsRole, // color, time control, date and so on
        AccuracyRole,
        VariantRole, // empty for standard chess, other games cannot be loaded
    };

    explicit SearchResults(GameSearch *search, QObject *parent = nullptr);

    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    GameSearch *search_;
};
