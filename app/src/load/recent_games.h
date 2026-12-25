// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QUrl>

class FriendGame;
class GameLoader;
class GameSession;
struct GameSummary;

// The files and the games from Chess.com that were opened last, newest first. They are only stored on this device.
// All windows of the app share the list, so it is read again before every use.
class RecentGames : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // One line for each game, no two the same
    Q_PROPERTY(QStringList names READ names NOTIFY changed FINAL)

public:
    RecentGames(GameSession *session, GameLoader *loader, FriendGame *friendGame, QObject *parent = nullptr);
    static RecentGames *create(QQmlEngine *engine, QJSEngine *);

    QStringList names() const;

    // Takes over what other windows have opened.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void open(int row);
    Q_INVOKABLE void clear();

signals:
    void changed();

private:
    struct Entry {
        QUrl address; // of a file or on Chess.com
        QString players = {}; // only for games from Chess.com

        bool operator==(const Entry &) const = default;
    };

    static QList<Entry> stored();
    void add(const Entry &entry);
    void store(const QList<Entry> &entries);

    GameLoader *loader_;
    QList<Entry> entries_;
};
